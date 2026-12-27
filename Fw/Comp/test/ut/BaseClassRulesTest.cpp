// ======================================================================
// \title  BaseClassRulesTest.cpp
// \brief  Rules-based tests for the object, port and component base classes
//
// The base classes are abstract or have protected constructors, so the
// tests use minimal derived classes, as generated code does, and drive
// them only through the public and protected interface of the bases.
// Expected behavior comes from a shadow model, never from private members.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Comp/ActiveComponentBase.hpp>
#include <Fw/Comp/PassiveComponentBase.hpp>
#include <Fw/Comp/QueuedComponentBase.hpp>
#include <Fw/Logger/Logger.hpp>
#include <Fw/Obj/SimpleObjRegistry.hpp>
#include <Fw/Port/InputSerializePort.hpp>
#include <Fw/Port/OutputSerializePort.hpp>
#include <Fw/Types/Serializable.hpp>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

// The deprecated join(void**) is still public interface, so it is still tested
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

// Defined by the port base class for use from a debugger; no header declares it
void setConnTrace(bool trace);

namespace {

//! Logger that keeps every message
class CapturingLogger : public Fw::Logger {
  public:
    void writeMessage(const Fw::ConstStringBase& message) override { this->m_messages.push_back(message.toChar()); }
    std::vector<std::string> m_messages;
};

//! Passive component with the protected interface made callable
class TestPassive : public Fw::PassiveComponentBase {
  public:
    explicit TestPassive(const char* name) : Fw::PassiveComponentBase(name) {}
    using Fw::PassiveComponentBase::getInstance;
    using Fw::PassiveComponentBase::init;
};

//! Output port that traces on every invocation, as generated typed ports do
class TestOutputPort : public Fw::OutputPortBase {
  public:
    using Fw::OutputPortBase::init;
    void invoke() { this->trace(); }
};

//! Input port that records its serialized invocations
class TestInputPort : public Fw::InputPortBase {
  public:
    using Fw::InputPortBase::init;
    Fw::SerializeStatus invokeSerial(Fw::LinearBufferBase& buffer) override {
        this->m_received.assign(buffer.getBuffAddr(), buffer.getBuffAddr() + buffer.getSize());
        this->m_calls++;
        return Fw::FW_SERIALIZE_OK;
    }
    std::vector<U8> m_received;
    U32 m_calls = 0;
};

//! What the last serial port callback saw
struct SerialCall {
    Fw::PassiveComponentBase* comp = nullptr;
    FwIndexType portNum = -1;
    std::vector<U8> bytes;
    U32 calls = 0;
};
SerialCall s_serialCall;

void serialCallback(Fw::PassiveComponentBase* comp, FwIndexType portNum, Fw::LinearBufferBase& buffer) {
    s_serialCall.comp = comp;
    s_serialCall.portNum = portNum;
    s_serialCall.bytes.assign(buffer.getBuffAddr(), buffer.getBuffAddr() + buffer.getSize());
    s_serialCall.calls++;
}

enum class Kind { OUTPUT, OUTPUT_SERIAL, INPUT, INPUT_SERIAL, PASSIVE_COMPONENT };

//! Model of one object
struct Object {
    Kind kind;
    std::string name;
    Fw::ObjBase* object;  //!< The object, as its base
    FwIndexType portNum;  //!< Port number given to an input serial port
    int peer;             //!< Index of the input an output is connected to, or -1
    bool overrideTrace;   //!< Whether the port overrides the global trace setting
    bool trace;           //!< The port's own trace setting
};

class BaseClassRulesTester {
  public:
    BaseClassRulesTester() : m_component("component"), m_globalTrace(false), m_nextName(0) {
        Fw::Logger::registerLogger(&this->m_logger);
        Fw::PortBase::setTrace(false);
    }

    ~BaseClassRulesTester() {
        Fw::PortBase::setTrace(false);
        Fw::Logger::registerLogger(nullptr);
    }

    // ----------------------------------------------------------------------
    // Rules (group: Objects)
    // ----------------------------------------------------------------------

    //! Create and initialize an object: it joins the registry
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, Create);

    //! Rename an object
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, Rename);

    //! Connect an output port to an input port
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, Connect);

    //! Invoke a connected output port with serialized arguments
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, InvokeSerial);

    //! Change the global or per-port trace settings
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, SetTrace);

    //! Invoke a connected tracing output port
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, InvokeTraced);

    //! Describe an object
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, ToString);

    //! Dump the whole registry
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, DumpAll);

    //! Dump the registry entries with one name
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, DumpByName);

    //! Clear the registry
    FW_RBT_DEFINE_RULE(BaseClassRulesTester, Objects, ClearRegistry);

  public:
    //! Apply the Objects rules in a random order
    void runRandomScenario(U32 steps) {
        Objects__Create create;
        Objects__Rename rename;
        Objects__Connect connect;
        Objects__InvokeSerial invokeSerial;
        Objects__SetTrace setTrace;
        Objects__InvokeTraced invokeTraced;
        Objects__ToString toString;
        Objects__DumpAll dumpAll;
        Objects__DumpByName dumpByName;
        Objects__ClearRegistry clearRegistry;
        STest::Rule<BaseClassRulesTester>* rules[] = {&create,   &create,       &rename,     &connect,
                                                      &connect,  &invokeSerial, &setTrace,   &invokeTraced,
                                                      &toString, &dumpAll,      &dumpByName, &clearRegistry};
        STest::RandomScenario<BaseClassRulesTester> random("Random Objects rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<BaseClassRulesTester> bounded("Bounded random Objects rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Pick an object index
    int pickObject() const {
        return static_cast<int>(STest::Pick::lowerUpper(0, static_cast<U32>(this->m_objects.size()) - 1));
    }

    //! Pick an object of one of two kinds, or -1 when there is none
    int pickKind(Kind first, Kind second, bool connectedOnly) const {
        std::vector<int> candidates;
        for (std::size_t index = 0; index < this->m_objects.size(); index++) {
            const Object& object = this->m_objects[index];
            if (((object.kind == first) || (object.kind == second)) && (!connectedOnly || (object.peer >= 0))) {
                candidates.push_back(static_cast<int>(index));
            }
        }
        if (candidates.empty()) {
            return -1;
        }
        return candidates[STest::Pick::lowerUpper(0, static_cast<U32>(candidates.size()) - 1)];
    }

    //! The description an object is expected to give of itself
    std::string describe(const Object& object) const {
        const char* prefix = "";
        switch (object.kind) {
            case Kind::PASSIVE_COMPONENT:
                return "Comp: " + object.name;
            case Kind::OUTPUT:
                prefix = "Output Port: ";
                break;
            case Kind::OUTPUT_SERIAL:
                prefix = "Output Serial Port: ";
                break;
            case Kind::INPUT:
                prefix = "Input Port: ";
                break;
            default:
                prefix = "Input Serial Port: ";
                break;
        }
        // A port reports whether it is connected and the name of what it is connected to
        if (object.peer >= 0) {
            return prefix + object.name + " C->(" + this->m_objects[static_cast<std::size_t>(object.peer)].name + ")";
        }
        return prefix + object.name + " NC->(None)";
    }

    //! The registry dump line expected for an entry
    std::string dumpLine(std::size_t entry) const {
        const Object& object = this->m_objects[static_cast<std::size_t>(this->m_registered[entry])];
        char pointer[32];
        (void)snprintf(pointer, sizeof pointer, "%p", static_cast<void*>(object.object));
        return "Entry: " + std::to_string(entry) + " Ptr: " + pointer + " Str: " + this->describe(object) + "\n";
    }

    //! Take the messages logged since the last call
    std::vector<std::string> takeMessages() {
        std::vector<std::string> messages;
        messages.swap(this->m_logger.m_messages);
        return messages;
    }

  private:
    CapturingLogger m_logger;                                //!< Receives trace and dump output
    Fw::SimpleObjRegistry m_registry;                        //!< Registry under test
    TestPassive m_component;                                 //!< Component that owns the input serial ports
    std::vector<std::unique_ptr<TestOutputPort>> m_outputs;  //!< Objects are kept alive for the whole test,
    std::vector<std::unique_ptr<Fw::OutputSerializePort>> m_serialOutputs;  //!< since the registry holds pointers
    std::vector<std::unique_ptr<TestInputPort>> m_inputs;
    std::vector<std::unique_ptr<Fw::InputSerializePort>> m_serialInputs;
    std::vector<std::unique_ptr<TestPassive>> m_components;
    std::vector<Object> m_objects;  //!< Model of every object created
    std::vector<int> m_registered;  //!< Indices of the objects in the registry, in order
    bool m_globalTrace;             //!< Model of the global trace setting
    U32 m_nextName;                 //!< Counter that keeps names unique
};

// ----------------------------------------------------------------------
// Rules
// ----------------------------------------------------------------------

bool BaseClassRulesTester::Objects__Create__precondition() const {
    // The registry asserts when it is full
    return this->m_registered.size() < FW_OBJ_SIMPLE_REG_ENTRIES;
}

void BaseClassRulesTester::Objects__Create__action() {
    Object object = {Kind::OUTPUT, "object" + std::to_string(this->m_nextName++), nullptr, -1, -1, false, false};
    object.kind = static_cast<Kind>(STest::Pick::lowerUpper(0, 4));
    // Ports start with the default name until they are named
    const bool named = (STest::Pick::lowerUpper(0, 3) != 0);
    switch (object.kind) {
        case Kind::OUTPUT: {
            this->m_outputs.emplace_back(new TestOutputPort());
            this->m_outputs.back()->init();
            object.object = this->m_outputs.back().get();
            break;
        }
        case Kind::OUTPUT_SERIAL: {
            this->m_serialOutputs.emplace_back(new Fw::OutputSerializePort());
            this->m_serialOutputs.back()->init();
            object.object = this->m_serialOutputs.back().get();
            break;
        }
        case Kind::INPUT: {
            this->m_inputs.emplace_back(new TestInputPort());
            this->m_inputs.back()->init();
            object.object = this->m_inputs.back().get();
            break;
        }
        case Kind::INPUT_SERIAL: {
            object.portNum = static_cast<FwIndexType>(STest::Pick::lowerUpper(0, 100));
            this->m_serialInputs.emplace_back(new Fw::InputSerializePort());
            Fw::InputSerializePort& port = *this->m_serialInputs.back();
            port.init();
            port.addCallComp(&this->m_component, serialCallback);
            port.setPortNum(object.portNum);
            object.object = &port;
            break;
        }
        default: {
            // A component is named at construction; no name gives the default name
            this->m_components.emplace_back(new TestPassive(named ? object.name.c_str() : nullptr));
            const FwEnumStoreType instance = static_cast<FwEnumStoreType>(STest::Pick::lowerUpper(0, 1000));
            const FwIdType idBase = STest::Pick::any();
            TestPassive& component = *this->m_components.back();
            ASSERT_EQ(0U, component.getIdBase());
            component.init(instance);
            component.setIdBase(idBase);
            ASSERT_EQ(instance, component.getInstance());
            ASSERT_EQ(idBase, component.getIdBase());
            component.deinit();
            object.object = &component;
            break;
        }
    }
    if (!named) {
        object.name = "NoName";
    } else if (object.kind != Kind::PASSIVE_COMPONENT) {
        ASSERT_STREQ("NoName", object.object->getObjName());
        object.object->setObjName(object.name.c_str());
    }
    ASSERT_STREQ(object.name.c_str(), object.object->getObjName());
    // Initialization registers the object
    this->m_registered.push_back(static_cast<int>(this->m_objects.size()));
    this->m_objects.push_back(object);
    ASSERT_TRUE(this->takeMessages().empty());
}

bool BaseClassRulesTester::Objects__Rename__precondition() const {
    return !this->m_objects.empty();
}

void BaseClassRulesTester::Objects__Rename__action() {
    Object& object = this->m_objects[static_cast<std::size_t>(this->pickObject())];
    object.name = "renamed" + std::to_string(this->m_nextName++);
    object.object->setObjName(object.name.c_str());
    ASSERT_STREQ(object.name.c_str(), object.object->getObjName());
}

bool BaseClassRulesTester::Objects__Connect__precondition() const {
    return (this->pickKind(Kind::OUTPUT, Kind::OUTPUT_SERIAL, false) >= 0) &&
           (this->pickKind(Kind::INPUT, Kind::INPUT_SERIAL, false) >= 0);
}

void BaseClassRulesTester::Objects__Connect__action() {
    const int output = this->pickKind(Kind::OUTPUT, Kind::OUTPUT_SERIAL, false);
    const int input = this->pickKind(Kind::INPUT, Kind::INPUT_SERIAL, false);
    Object& object = this->m_objects[static_cast<std::size_t>(output)];
    Fw::OutputPortBase* const port = static_cast<Fw::OutputPortBase*>(object.object);
    ASSERT_EQ(object.peer >= 0, port->isConnected());
    // Connecting again replaces the earlier connection
    port->registerSerialPort(static_cast<Fw::InputPortBase*>(this->m_objects[static_cast<std::size_t>(input)].object));
    object.peer = input;
    ASSERT_TRUE(port->isConnected());
    // Input ports are never the connected side
    ASSERT_FALSE(static_cast<Fw::PortBase*>(this->m_objects[static_cast<std::size_t>(input)].object)->isConnected());
}

bool BaseClassRulesTester::Objects__InvokeSerial__precondition() const {
    return this->pickKind(Kind::OUTPUT, Kind::OUTPUT_SERIAL, true) >= 0;
}

void BaseClassRulesTester::Objects__InvokeSerial__action() {
    const Object& output =
        this->m_objects[static_cast<std::size_t>(this->pickKind(Kind::OUTPUT, Kind::OUTPUT_SERIAL, true))];
    const Object& input = this->m_objects[static_cast<std::size_t>(output.peer)];
    U8 bytes[16];
    const FwSizeType size = STest::Pick::lowerUpper(1, sizeof bytes);
    for (U8& byte : bytes) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.setBuffLen(size));
    const std::vector<U8> expected(bytes, bytes + size);
    const U32 callbackCalls = s_serialCall.calls;
    Fw::OutputPortBase* const port = static_cast<Fw::OutputPortBase*>(output.object);
    if (input.kind == Kind::INPUT) {
        // The input port receives the serialized arguments
        TestInputPort* const receiver = static_cast<TestInputPort*>(input.object);
        const U32 calls = receiver->m_calls;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, port->invokeSerial(buffer));
        ASSERT_EQ(calls + 1, receiver->m_calls);
        ASSERT_EQ(expected, receiver->m_received);
        ASSERT_EQ(callbackCalls, s_serialCall.calls);
    } else {
        // The input serial port hands them to its component callback with its port number
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, port->invokeSerial(buffer));
        ASSERT_EQ(callbackCalls + 1, s_serialCall.calls);
        ASSERT_EQ(&this->m_component, s_serialCall.comp);
        ASSERT_EQ(input.portNum, s_serialCall.portNum);
        ASSERT_EQ(expected, s_serialCall.bytes);
    }
    // Serialized invocation is not traced
    ASSERT_TRUE(this->takeMessages().empty());
}

bool BaseClassRulesTester::Objects__SetTrace__precondition() const {
    return true;
}

void BaseClassRulesTester::Objects__SetTrace__action() {
    const int port = this->pickKind(Kind::OUTPUT, Kind::OUTPUT, false);
    if ((port < 0) || (STest::Pick::lowerUpper(0, 1) == 0)) {
        this->m_globalTrace = (STest::Pick::lowerUpper(0, 1) == 1);
        Fw::PortBase::setTrace(this->m_globalTrace);
    } else {
        Object& object = this->m_objects[static_cast<std::size_t>(port)];
        object.overrideTrace = (STest::Pick::lowerUpper(0, 1) == 1);
        object.trace = (STest::Pick::lowerUpper(0, 1) == 1);
        static_cast<Fw::PortBase*>(object.object)->ovrTrace(object.overrideTrace, object.trace);
    }
}

bool BaseClassRulesTester::Objects__InvokeTraced__precondition() const {
    return this->pickKind(Kind::OUTPUT, Kind::OUTPUT, true) >= 0;
}

void BaseClassRulesTester::Objects__InvokeTraced__action() {
    const Object& object = this->m_objects[static_cast<std::size_t>(this->pickKind(Kind::OUTPUT, Kind::OUTPUT, true))];
    static_cast<TestOutputPort*>(object.object)->invoke();
    const std::vector<std::string> messages = this->takeMessages();
    // The port's own setting wins when it overrides; otherwise the global setting applies
    const bool traced = object.overrideTrace ? object.trace : this->m_globalTrace;
    if (traced) {
        ASSERT_EQ(1U, messages.size());
        ASSERT_EQ("Trace: " + object.name + "\n", messages[0]);
    } else {
        ASSERT_TRUE(messages.empty());
    }
}

bool BaseClassRulesTester::Objects__ToString__precondition() const {
    return !this->m_objects.empty();
}

void BaseClassRulesTester::Objects__ToString__action() {
    const Object& object = this->m_objects[static_cast<std::size_t>(this->pickObject())];
    const std::string expected = this->describe(object);
    char text[FW_OBJ_SIMPLE_REG_BUFF_SIZE];
    object.object->toString(text, sizeof text);
    ASSERT_EQ(expected, text);
    // A buffer that is too small for the description still gets terminated text
    const FwSizeType small = STest::Pick::lowerUpper(1, static_cast<U32>(expected.size()));
    text[small - 1] = 'x';
    object.object->toString(text, small);
    ASSERT_LT(strnlen(text, small), small);
}

bool BaseClassRulesTester::Objects__DumpAll__precondition() const {
    return true;
}

void BaseClassRulesTester::Objects__DumpAll__action() {
    this->m_registry.dump();
    const std::vector<std::string> messages = this->takeMessages();
    // One line per registered object, in registration order
    ASSERT_EQ(this->m_registered.size(), messages.size());
    for (std::size_t entry = 0; entry < messages.size(); entry++) {
        ASSERT_EQ(this->dumpLine(entry), messages[entry]);
    }
}

bool BaseClassRulesTester::Objects__DumpByName__precondition() const {
    return true;
}

void BaseClassRulesTester::Objects__DumpByName__action() {
    // Usually the name of an existing object, sometimes a name nothing has
    std::string name = "absent";
    if (!this->m_objects.empty() && (STest::Pick::lowerUpper(0, 4) != 0)) {
        name = this->m_objects[static_cast<std::size_t>(this->pickObject())].name;
    }
    std::vector<std::string> expected;
    for (std::size_t entry = 0; entry < this->m_registered.size(); entry++) {
        if (this->m_objects[static_cast<std::size_t>(this->m_registered[entry])].name == name) {
            expected.push_back(this->dumpLine(entry));
        }
    }
    this->m_registry.dump(name.c_str());
    ASSERT_EQ(expected, this->takeMessages());
}

bool BaseClassRulesTester::Objects__ClearRegistry__precondition() const {
    // Only once the registry holds many objects
    return this->m_registered.size() >= 100;
}

void BaseClassRulesTester::Objects__ClearRegistry__action() {
    this->m_registry.clear();
    this->m_registered.clear();
    this->m_registry.dump();
    ASSERT_TRUE(this->takeMessages().empty());
}

// ----------------------------------------------------------------------
// Queued and active components
// ----------------------------------------------------------------------

//! Value whose dispatch reports an error
constexpr I32 ERROR_VALUE = -1;

//! Active component that dispatches I32 messages from its queue
class TestActive : public Fw::ActiveComponentBase {
  public:
    explicit TestActive(const char* name) : Fw::ActiveComponentBase(name) {}
    using Fw::ActiveComponentBase::init;
    using Fw::QueuedComponentBase::createQueue;
    using Fw::QueuedComponentBase::dispatchAvailableMessages;
    using Fw::QueuedComponentBase::getNumMsgsDropped;
    using Fw::QueuedComponentBase::incNumMsgDropped;

    //! Queue a value, as a generated port handler does
    Os::Queue::Status send(I32 value) {
        U8 bytes[sizeof(I32)];
        Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(value));
        return this->m_queue.send(buffer, 0, Os::Queue::BlockingType::NONBLOCKING);
    }

    void preamble() override {
        Fw::ActiveComponentBase::preamble();
        this->m_events.push_back("preamble");
    }

    void finalizer() override {
        Fw::ActiveComponentBase::finalizer();
        this->m_events.push_back("finalizer");
    }

    MsgDispatchStatus doDispatch() override {
        U8 bytes[sizeof(I32)];
        Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
        FwQueuePriorityType priority = 0;
        EXPECT_EQ(Os::Queue::Status::OP_OK, this->m_queue.receive(buffer, Os::Queue::BlockingType::BLOCKING, priority));
        I32 value = 0;
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeTo(value));
        if (value == ACTIVE_COMPONENT_EXIT) {
            this->m_events.push_back("exit");
            return MSG_DISPATCH_EXIT;
        }
        this->m_events.push_back(std::to_string(value));
        return (value == ERROR_VALUE) ? MSG_DISPATCH_ERROR : MSG_DISPATCH_OK;
    }

    std::vector<std::string> m_events;  //!< Everything the task did, in order
};

//! A random message value that neither requests exit nor reports an error
I32 pickValue() {
    return static_cast<I32>(STest::Pick::lowerUpper(1, 1000000));
}

}  // namespace

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(BaseClassRules, RandomObjects) {
    STest::Random::seed();
    BaseClassRulesTester tester;
    tester.runRandomScenario(5000);
}

TEST(BaseClassRules, ObjectsWithoutRegistry) {
    // Without a registry, initialization registers nowhere and logging goes nowhere
    TestPassive component("alone");
    component.init(3);
    ASSERT_EQ(3, component.getInstance());
    ASSERT_STREQ("alone", component.getObjName());
    {
        Fw::SimpleObjRegistry registry;
        registry.dump();
        registry.dump("alone");
    }
    // The registry detaches itself when it is destroyed
    TestPassive later("later");
    later.init(4);
    ASSERT_EQ(4, later.getInstance());
}

TEST(BaseClassRules, Descriptions) {
    // The bases that the rules do not instantiate directly describe themselves too
    class TestObject : public Fw::ObjBase {
      public:
        explicit TestObject(const char* name) : Fw::ObjBase(name) {}
    };
    class TestPort : public Fw::PortBase {};
    class TestQueued : public Fw::QueuedComponentBase {
      public:
        explicit TestQueued(const char* name) : Fw::QueuedComponentBase(name) {}
        MsgDispatchStatus doDispatch() override { return MSG_DISPATCH_EMPTY; }
    };
    char text[64];
    TestObject object("thing");
    object.toString(text, sizeof text);
    ASSERT_STREQ("Obj: thing", text);
    // Text that does not fit is cut short but stays terminated
    text[3] = 'x';
    object.toString(text, 4);
    ASSERT_LT(strnlen(text, 4), 4U);

    TestPort port;
    ASSERT_FALSE(port.isConnected());
    static_cast<Fw::ObjBase&>(port).toString(text, sizeof text);
    ASSERT_STREQ("Port: NoName NC->(None)", text);

    TestQueued queued("line");
    static_cast<Fw::ObjBase&>(queued).toString(text, sizeof text);
    ASSERT_STREQ("QueueComp: line", text);

    // The free function is the debugger-callable switch for global port tracing
    CapturingLogger logger;
    Fw::Logger::registerLogger(&logger);
    TestOutputPort output;
    TestInputPort input;
    output.setObjName("traced");
    output.registerSerialPort(&input);
    setConnTrace(true);
    output.invoke();
    setConnTrace(false);
    output.invoke();
    Fw::Logger::registerLogger(nullptr);
    ASSERT_EQ(std::vector<std::string>{"Trace: traced\n"}, logger.m_messages);
}

TEST(BaseClassRules, QueuedDispatch) {
    STest::Random::seed();
    constexpr FwSizeType DEPTH = 10;
    TestActive component("queued");
    component.init(7);
    ASSERT_EQ(Os::Queue::Status::OP_OK, component.createQueue(DEPTH, sizeof(I32)));
    char text[64];
    static_cast<Fw::ObjBase&>(component).toString(text, sizeof text);
    ASSERT_STREQ("ActComp: queued", text);

    std::deque<I32> queued;
    FwSizeType dropped = 0;
    for (U32 step = 0; step < 2000; step++) {
        switch (STest::Pick::lowerUpper(0, 3)) {
            case 0:
            case 1: {
                // Send: a full queue refuses the message, which the sender counts as dropped
                const I32 value = (STest::Pick::lowerUpper(0, 9) == 0) ? ERROR_VALUE : pickValue();
                const Os::Queue::Status status = component.send(value);
                if (queued.size() < DEPTH) {
                    ASSERT_EQ(Os::Queue::Status::OP_OK, status);
                    queued.push_back(value);
                } else {
                    ASSERT_EQ(Os::Queue::Status::FULL, status);
                    component.incNumMsgDropped();
                    dropped++;
                }
                break;
            }
            case 2: {
                // Dispatch everything available: stops after the first message that reports an error
                std::vector<std::string> expected;
                Fw::QueuedComponentBase::MsgDispatchStatus expectedStatus = Fw::QueuedComponentBase::MSG_DISPATCH_OK;
                while (!queued.empty() && (expectedStatus == Fw::QueuedComponentBase::MSG_DISPATCH_OK)) {
                    expected.push_back(std::to_string(queued.front()));
                    if (queued.front() == ERROR_VALUE) {
                        expectedStatus = Fw::QueuedComponentBase::MSG_DISPATCH_ERROR;
                    }
                    queued.pop_front();
                }
                ASSERT_EQ(expectedStatus, component.dispatchAvailableMessages());
                ASSERT_EQ(expected, component.m_events);
                component.m_events.clear();
                break;
            }
            default:
                ASSERT_EQ(dropped, component.getNumMsgsDropped());
                break;
        }
    }
    component.deinit();
}

TEST(BaseClassRules, ActiveLifecycle) {
    STest::Random::seed();
    for (U32 iteration = 0; iteration < 20; iteration++) {
        TestActive component("active");
        component.init(static_cast<FwEnumStoreType>(iteration));
        const FwSizeType count = STest::Pick::lowerUpper(0, 20);
        ASSERT_EQ(Os::Queue::Status::OP_OK, component.createQueue(count + 1, sizeof(I32)));
        // Messages are sent before or after the task starts; the order of dispatch is the order sent
        const bool startFirst = (STest::Pick::lowerUpper(0, 1) == 1);
        if (startFirst) {
            component.start();
        }
        std::vector<std::string> expected = {"preamble"};
        for (FwSizeType index = 0; index < count; index++) {
            const I32 value = pickValue();
            ASSERT_EQ(Os::Queue::Status::OP_OK, component.send(value));
            expected.push_back(std::to_string(value));
        }
        if (!startFirst) {
            component.start();
        }
        // The exit request ends the task after the finalizer has run
        component.exit();
        expected.push_back("exit");
        expected.push_back("finalizer");
        if (STest::Pick::lowerUpper(0, 1) == 1) {
            ASSERT_EQ(Os::Task::Status::OP_OK, component.join());
        } else {
            void* ignored = nullptr;
            ASSERT_EQ(Os::Task::Status::OP_OK, component.join(&ignored));
        }
        ASSERT_EQ(expected, component.m_events);
        component.deinit();
    }
}

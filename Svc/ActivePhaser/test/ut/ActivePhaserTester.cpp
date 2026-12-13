// ======================================================================
// \title  ActivePhaserTester.cpp
// \author mstarch
// \brief  cpp file for ActivePhaser component test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "ActivePhaserTester.hpp"
#include <string>

namespace Svc {

void FauxPhaser::register_child(TestChild& child) {
    child.runtime = 0;
    children.push_back(child);
    current = children.begin();
    state = FauxPhaser::END_OF_CYCLE;
}

FauxPhaser::State FauxPhaser::run(U32 tick_of_cycle, U32 cycle_length) {
    // End of cycle, reset and the above machine will check
    if (current == children.end() && tick_of_cycle >= cycle_length) {
        current = children.begin();
        current->runtime = 0;
        state = FauxPhaser::END_OF_CYCLE;
    }
    // Current child reaches the end of children, or end of cycle hasn't been reached yet
    else if (current == children.end() || tick_of_cycle < current->actual_start) {
        state = FauxPhaser::IDLE;
    }
    // Runtime has expired pull the next child out of the list
    else if (current->runtime == current->actual_length &&
             (state == FauxPhaser::RUNNING || state == FauxPhaser::STARTING)) {
        bool finished_on_time = (current->length == current->actual_length);
        current++;
        if (current < children.end()) {
            current->runtime = 0;
        }
        // A child has run long, the machine is forced to idle before starting the next child to avoid a short cycle
        state = finished_on_time ? FauxPhaser::STARTING : FauxPhaser::IDLE;
    }
    // Running the current child
    else if (state == FauxPhaser::RUNNING || state == FauxPhaser::STARTING) {
        state = FauxPhaser::RUNNING;
    }
    // End-of-cycle reset
    else if (state == FauxPhaser::END_OF_CYCLE || tick_of_cycle >= current->actual_start) {
        current->runtime = 0;
        state = FauxPhaser::STARTING;
    } else {
        EXPECT_FALSE(1);
    }
    if (current < children.end()) {
        current->runtime++;
    }
    return state;
}

TestChild* FauxPhaser ::active() {
    return &*current;
}

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ActivePhaserTester ::ActivePhaserTester()
    : ActivePhaserGTestBase("ActivePhaserTester", ActivePhaserTester::MAX_HISTORY_SIZE),
      component("ActivePhaser"),
      active(nullptr),
      m_start_counter(0),
      m_nominal(true),
      m_on_time(true),
      m_blocked_ticks(0) {
    this->initComponents();
    this->connectPorts();
}

ActivePhaserTester ::~ActivePhaserTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Test helpers
// ----------------------------------------------------------------------

void ActivePhaserTester ::create_child(FwIndexType port, U32 length, U32 start, U32 context, U32 lethargy) {
    TestChild child;
    child.port = port;
    child.length = length;
    child.start = start;
    // FIXME: It is quite confusing because child.actual_start is not affected by the previous task's
    // child.actual_length. m_start_counter only increments the expected child.length. Is this correct? It seems like
    // actual_start is not, in fact, actual, because if it is, m_start_counter = child.actual_start +
    // child.actual_length, which further influences actual_start. But since child.actual_start is only affected by
    // expected length, I suggest renaming it to expected_start, then checking EXPECT_LE(current.expected_start, m_ticks
    // % m_cycle) below would make more sense, since m_ticks contains lethargy and makes it a real actual_start.
    child.actual_start = (start != ActivePhaser::DONT_CARE) ? start : m_start_counter;
    child.context = context;
    child.actual_length = length + lethargy;

    m_start_counter = child.actual_start + child.length;
    children.push_back(child);
    mock.register_child(child);
    component.register_phased(child.port, child.length, child.start, child.context);
}

/**
 * Execute a tick for both the ActivePhaser component and the FauxPhaser.
 * When the tick reaches the end fo the cycle, check assertions.
 *
 * @returns True if the end of cycle (i.e., start of a new cycle) is reached, and False otherwise.
 */
bool ActivePhaserTester ::new_cycle(U64 cycle_number) {
    FauxPhaser::State response = mock.run(m_ticks, m_cycle);
    this->send_cycle();

    switch (response) {
        // End of cycle checks and resets ticks
        case FauxPhaser::END_OF_CYCLE:
            check_cycle(cycle_number);
            m_ticks = 0;
            return true;  // Cycle done
        // Do dispatch of component
        case FauxPhaser::IDLE:
        case FauxPhaser::STARTING:
            this->dispatch_cycle();
        // Cascade intended, increment ticks as long as cycle is not finished
        // fall through
        case FauxPhaser::RUNNING:
        default:
            m_ticks++;
            break;
    }
    return response == FauxPhaser::END_OF_CYCLE;  // This cycle not done
}

void ActivePhaserTester ::send_cycle() {
    Os::RawTime cycleStart;
    this->invoke_to_CycleIn(0, cycleStart);
}

void ActivePhaserTester ::dispatch_cycle() {
    // The first message is the queued CycleIn, which posts a Tick. The second is that Tick.
    component.doDispatch();
    component.doDispatch();
}

void ActivePhaserTester ::check_cycle(U64 outer) {
    std::map<FwIndexType, U32> counts;
    // Iterate through the deque and much calls
    for (std::deque<TestChild>::iterator it = children.begin(); it != children.end(); ++it) {
        TestChild* child = &*it;

        ASSERT_GT(static_cast<FwAssertArgType>(calls[child->port].size()), 0)
            << "Child attached to port " << child->port << " and actual start " << child->actual_start
            << " not called in cycle number " << outer;
        CallContext call = calls[child->port].front();
        calls[child->port].pop_front();
        ASSERT_EQ(call.port, it->port) << "Unexpected port on call context";
        if (child->context != ActivePhaser::DONT_CARE) {
            ASSERT_EQ(call.context, outer % (child->context / m_cycle))
                << "Subdividing context bad for port " << child->port << " and outer loop " << outer;
        } else {
            ASSERT_EQ(static_cast<FwAssertArgType>(counts[child->port]), call.context)
                << "Sequential context bad for port " << child->port << " and child start " << child->actual_start;
            counts[child->port] = counts[child->port] + 1;
        }
    }
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ActivePhaserTester ::test_nominal_child() {
    // Test parameters
    m_cycle = 100, m_ticks = 0, m_nominal = true;
    // Child configuration
    component.configure(m_cycle);
    create_child(0, 5);

    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        ASSERT_EVENTS_MissedDeadline_SIZE(0);
    }
}

void ActivePhaserTester ::test_nominal_children() {
    // Test parameters
    m_cycle = 100, m_ticks = 0, m_nominal = true;
    // Child configuration
    component.configure(m_cycle);
    create_child(0, 5);
    create_child(0, 5);
    create_child(1, 5);

    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        ASSERT_EVENTS_MissedDeadline_SIZE(0);
    }
}

void ActivePhaserTester ::test_unruly_children() {
    // Test parameters
    m_cycle = 100, m_ticks = 0, m_nominal = true;
    // Child configuration
    component.configure(m_cycle);
    create_child(0, 5);
    create_child(0, 5, 8);
    create_child(1, 5, ActivePhaser::DONT_CARE, 1000);
    create_child(0, 1, 23);
    create_child(2, 1);
    create_child(5, 30, 25, 2000);

    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        ASSERT_EVENTS_MissedDeadline_SIZE(0);
    }
}

void ActivePhaserTester ::test_lethargic_child() {
    // Test parameters
    m_cycle = 100, m_ticks = 0, m_nominal = false;
    U32 throttle = 5;
    // Child configuration
    component.configure(m_cycle);
    create_child(0, 5, ActivePhaser::DONT_CARE, ActivePhaser::DONT_CARE, 5);

    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        // Check as long as throttle
        if (throttle > 0) {
            ASSERT_EVENTS_MissedDeadline_SIZE(1);
            ASSERT_EVENTS_MissedDeadline(0, 0, 0, 5, 5);
            clearEvents();
            throttle--;
        }
        m_ticks = 0;
    }
}

void ActivePhaserTester ::test_lethargic_children(bool adjust_initial, U64 cycles, U32 tick_start) {
    // Test parameters
    m_cycle = 100, m_ticks = 0, m_nominal = false;
    U32 throttle = 5;
    // Child configuration
    component.configure(m_cycle);

    create_child(0, 5, (adjust_initial) ? 2 : ActivePhaser::DONT_CARE, ActivePhaser::DONT_CARE, 5);
    create_child(0, 5, 8, ActivePhaser::DONT_CARE, 1);
    create_child(1, 5, ActivePhaser::DONT_CARE, 1000, 5);
    create_child(0, 1, 23);
    create_child(2, 1, ActivePhaser::DONT_CARE, ActivePhaser::DONT_CARE, 1);
    create_child(5, 30, 25, 2000, 80);

    // Fast-forward time
    if (tick_start != 0xFFFFFFFF) {
        tick_start = tick_start / m_cycle * m_cycle;  // Force to the nearest multiple of m_cycle
        component.m_ticks = tick_start - 1;           // Right before the last start
        component.m_last_cycle_ticks = tick_start - m_cycle;
        component.m_state.current = component.m_state.used;
        component.m_cycle_count -= 1;
    }
    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        // this->new_cycle(); // Kick start next cycle for the evrs
        //  Check as long as throttle
        if (throttle > 0) {
            ASSERT_EVENTS_MissedDeadline_SIZE(5);
            ASSERT_EVENTS_MissedDeadline(0, 0, (adjust_initial) ? 2 : 0, 5, 5);
            ASSERT_EVENTS_MissedDeadline(1, 0, 8, 5, 1);
            ASSERT_EVENTS_MissedDeadline(2, 1, 13, 5, 5);
            ASSERT_EVENTS_MissedDeadline(3, 2, 24, 1, 1);
            ASSERT_EVENTS_MissedDeadline(4, 5, 25, 30, 80);
            clearEvents();
            throttle -= 5;
        }
    }
}

void ActivePhaserTester ::test_rollover() {
    U32 cycle_start = 4294960000lu;
    this->test_lethargic_children(true, 1000llu, cycle_start);
    ASSERT_LT(component.m_ticks, cycle_start) << "Component rollover failed";
}

void ActivePhaserTester ::test_blocking_child() {
    const U32 length = 2;
    const U32 blocked_ticks = 5;
    m_cycle = 10;
    component.configure(m_cycle);
    component.register_phased(0, length);
    component.register_phased(1, 1);  // Starts right after the first child
    // The first child call blocks the thread while more cycles arrive than the queue can hold
    m_blocked_ticks = blocked_ticks;

    this->send_cycle();
    this->dispatch_cycle();
    ASSERT_EQ(calls[0].size(), 1U);
    ASSERT_EVENTS_MissedDeadline_SIZE(0);

    // The blocked child returned, so the queued cycle and its Tick finish it
    this->dispatch_cycle();
    ASSERT_EVENTS_MissedDeadline_SIZE(1);
    ASSERT_EVENTS_MissedDeadline(0, 0, 0, length, blocked_ticks - length);
    ASSERT_TRUE(calls[1].empty()) << "A late child must delay the next child by one tick";

    this->send_cycle();
    this->dispatch_cycle();
    ASSERT_EQ(calls[1].size(), 1U);
    ASSERT_EVENTS_MissedDeadline_SIZE(1);
}

void ActivePhaserTester ::test_length_at_cycle() {
    m_cycle = 100, m_ticks = 0, m_nominal = true;
    component.configure(m_cycle);
    // A window as long as the whole cycle is the largest accepted length
    create_child(0, m_cycle);
    ASSERT_EQ(component.m_state.used, 1U);
    ASSERT_EQ(component.m_state.entries[0].length_ticks, m_cycle);
    ASSERT_EQ(component.m_state.entries[0].start_ticks, 0U);

    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        ASSERT_EVENTS_MissedDeadline_SIZE(0);
    }
}

void ActivePhaserTester ::test_length_past_cycle() {
    m_cycle = 100;
    component.configure(m_cycle);
    ASSERT_DEATH_IF_SUPPORTED(component.register_phased(0, m_cycle + 1), "ActivePhaser.cpp");
}

void ActivePhaserTester ::test_port_at_limit() {
    const FwIndexType lastPort = static_cast<FwIndexType>(component.getNum_PhaserMemberOut_OutputPorts() - 1);
    m_cycle = 100, m_ticks = 0, m_nominal = true;
    component.configure(m_cycle);
    create_child(0, 5);
    create_child(lastPort, 5);
    ASSERT_EQ(component.m_state.used, 2U);
    ASSERT_EQ(component.m_state.entries[0].port, 0);
    ASSERT_EQ(component.m_state.entries[1].port, lastPort);

    // check_cycle fails unless both ports are called once per cycle
    for (U64 i = 0; i < MAX_CYCLES; i++) {
        while (!this->new_cycle(i)) {
        }
        ASSERT_EVENTS_MissedDeadline_SIZE(0);
    }
    ASSERT_TRUE(calls[0].empty());
    ASSERT_TRUE(calls[lastPort].empty());
}

void ActivePhaserTester ::test_port_past_limit() {
    const FwIndexType pastLastPort = component.getNum_PhaserMemberOut_OutputPorts();
    m_cycle = 100;
    component.configure(m_cycle);
    ASSERT_DEATH_IF_SUPPORTED(component.register_phased(pastLastPort, 5), "ActivePhaser.cpp");
}

void ActivePhaserTester ::test_children_at_limit() {
    const U32 maxChildren = ActivePhaser::MAX_CHILDREN;
    m_cycle = maxChildren;
    component.configure(m_cycle);
    // MAX_CHILDREN one-tick children fill the table and the cycle
    for (U32 i = 0; i < maxChildren; i++) {
        component.register_phased(0, 1);
    }
    ASSERT_EQ(component.m_state.used, maxChildren);
    ASSERT_EQ(component.m_state.entries[maxChildren - 1].start_ticks, maxChildren - 1);
}

void ActivePhaserTester ::test_children_past_limit() {
    const U32 maxChildren = ActivePhaser::MAX_CHILDREN;
    // Twice the table size, so that only the table limit can reject the registration
    m_cycle = 2 * maxChildren;
    component.configure(m_cycle);
    for (U32 i = 0; i < maxChildren; i++) {
        component.register_phased(0, 1);
    }
    // The table check reports the entries used, then the table size
    ASSERT_DEATH_IF_SUPPORTED(
        component.register_phased(0, 1),
        "ActivePhaser\\.cpp:[0-9]+\" " + std::to_string(maxChildren) + " " + std::to_string(maxChildren) + "\n");
}

void ActivePhaserTester ::test_start_at_limit() {
    const U32 length = 10;
    m_cycle = 100;
    component.configure(m_cycle);
    // The latest accepted start leaves exactly the length before the end of the cycle
    component.register_phased(0, length, m_cycle - length);
    ASSERT_EQ(component.m_state.used, 1U);
    ASSERT_EQ(component.m_state.entries[0].start_ticks, m_cycle - length);
}

void ActivePhaserTester ::test_start_past_limit() {
    const U32 length = 10;
    m_cycle = 100;
    component.configure(m_cycle);
    const U32 start = m_cycle - length + 1;
    // The start check reports the start, the length, then the cycle
    ASSERT_DEATH_IF_SUPPORTED(component.register_phased(0, length, start),
                              "ActivePhaser\\.cpp:[0-9]+\" " + std::to_string(start) + " " + std::to_string(length) +
                                  " " + std::to_string(m_cycle) + "\n");
}

void ActivePhaserTester ::test_context_at_limit() {
    m_cycle = 100;
    component.configure(m_cycle);
    // The smallest accepted user context is one more than the cycle
    component.register_phased(0, 5, ActivePhaser::DONT_CARE, m_cycle + 1);
    ASSERT_EQ(component.m_state.used, 1U);
    ASSERT_EQ(component.m_state.entries[0].context, 1U);
}

void ActivePhaserTester ::test_context_past_limit() {
    m_cycle = 100;
    component.configure(m_cycle);
    // The context check reports the user context, then the cycle
    ASSERT_DEATH_IF_SUPPORTED(
        component.register_phased(0, 5, ActivePhaser::DONT_CARE, m_cycle),
        "ActivePhaser\\.cpp:[0-9]+\" " + std::to_string(m_cycle) + " " + std::to_string(m_cycle) + "\n");
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

/**
 * Invoked when the active phaser component writes to its output ports
 */
void ActivePhaserTester ::from_PhaserMemberOut_handler(const FwIndexType portNum, U32 context) {
    if (children.empty()) {
        // The test registered its children with the component only, so there is no faux phaser to consult
        CallContext direct_call;
        direct_call.port = portNum;
        direct_call.context = context;
        direct_call.tick = 0;
        calls[portNum].push_back(direct_call);
        // Cycles keep arriving while this call holds the component thread
        const U32 cycles = m_blocked_ticks;
        m_blocked_ticks = 0;
        for (U32 i = 0; i < cycles; i++) {
            this->send_cycle();
        }
        return;
    }
    active = mock.active();
    EXPECT_NE(active, nullptr) << "Component run when none should be active";
    if (!active) {
        return;
    }

    TestChild& current = *active;
    // Build a call context and add it to the list of calls
    CallContext call;
    call.context = context;
    call.port = portNum;
    call.tick = m_ticks % m_cycle;
    calls[portNum].push_back(call);

    EXPECT_EQ(current.port, portNum) << "Child attached to invalid port";
    if (m_nominal) {
        EXPECT_EQ(current.actual_start, m_ticks % m_cycle);
    } else {
        EXPECT_LE(current.actual_start, m_ticks % m_cycle);
    }
}

}  // namespace Svc

#include <Fw/Comp/QueuedComponentBase.hpp>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Os/QueueString.hpp>

#include <cstdio>

namespace Fw {

QueuedComponentBase::QueuedComponentBase(const char* name)
    : PassiveComponentBase(name), m_msgsDropped(0), m_memIdentifier(0), m_customMemIdentifierSet(false) {}

QueuedComponentBase::~QueuedComponentBase() {}

void QueuedComponentBase::init(FwEnumStoreType instance) {
    PassiveComponentBase::init(instance);
}

void QueuedComponentBase::deinit() {
    this->m_queue.teardown();
}

void QueuedComponentBase::setMemAllocIdentifier(FwEnumStoreType identifier) {
    // The identifier is only read by createQueue(); a call after the queue is created would have no effect
    FW_ASSERT(this->m_queue.getDepth() == 0, static_cast<FwAssertArgType>(identifier));
    this->m_memIdentifier = identifier;
    this->m_customMemIdentifierSet = true;
}

#if FW_OBJECT_TO_STRING == 1
const char* QueuedComponentBase::getToStringFormatString() {
    return "QueueComp: %s";
}
#endif

Os::Queue::Status QueuedComponentBase::createQueue(FwSizeType depth, FwSizeType msgSize) {
    Os::QueueString queueName;
#if FW_OBJECT_NAMES == 1
    queueName = this->m_objName;
#else
    // Truncation of a queue name is benign
    (void)queueName.format("CompQ_%" PRI_FwSizeType, Os::Queue::getNumQueues());
#endif
    const FwEnumStoreType queueIdentifier =
        this->m_customMemIdentifierSet ? this->m_memIdentifier : this->getInstance();
    return this->m_queue.create(queueIdentifier, queueName, depth, msgSize);
}

FwSizeType QueuedComponentBase::getNumMsgsDropped() {
    return this->m_msgsDropped.load(std::memory_order_relaxed);
}

void QueuedComponentBase::incNumMsgDropped() {
    (void)this->m_msgsDropped.fetch_add(1, std::memory_order_relaxed);
}

Fw::QueuedComponentBase::MsgDispatchStatus QueuedComponentBase::dispatchAvailableMessages() {
    MsgDispatchStatus status = MSG_DISPATCH_OK;
    const FwSizeType num_messages = this->m_queue.getMessagesAvailable();
    for (FwSizeType i = 0; i < num_messages; i++) {
        status = this->doDispatch();
        if (status != MSG_DISPATCH_OK) {
            break;
        }
    }
    return status;
}
}  // namespace Fw

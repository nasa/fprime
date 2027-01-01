/*
 * ActiveComponentBase.hpp
 *
 *  Created on: Aug 14, 2012
 *      Author: tcanham
 */

/*
 * Description:
 */
#ifndef FW_QUEUED_COMPONENT_BASE_HPP
#define FW_QUEUED_COMPONENT_BASE_HPP

#include <Fw/Comp/PassiveComponentBase.hpp>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Os/Queue.hpp>
#include <Os/Task.hpp>
#include <atomic>

namespace Fw {
class QueuedComponentBase : public PassiveComponentBase {
  public:
    // Note: Had to make MsgDispatchStatus public for LLVM.
    typedef enum {
        MSG_DISPATCH_OK,     //!< Dispatch was normal
        MSG_DISPATCH_EMPTY,  //!< No more messages in the queue
        MSG_DISPATCH_ERROR,  //!< Errors dispatching messages
        MSG_DISPATCH_EXIT    //!< A message was sent requesting an exit of the loop
    } MsgDispatchStatus;
    void deinit() override;  //!< Allows de-initialization on teardown

    //! \brief set the identifier used when creating the component's dispatch queue
    //!
    //! By default createQueue() passes the component instance as the `id` argument of Os::Queue::create(). This
    //! overrides that identifier. The queue implementation uses it as the memory allocation identifier and, for
    //! Os::Generic::PriorityMemQueue, as the key matched against
    //! Os::Generic::PriorityMemQueue::QueueConfig::instanceId.
    //!
    //! This only affects the component's dispatch queue created by createQueue(), not other memory the component may
    //! allocate with its instance as the identifier.
    //!
    //! \warning Must be called before the queue is created, i.e. before the component's init(). Asserts otherwise.
    //! \warning If the queue is configured through Os::Generic::PriorityMemQueue::configure(), the configuration entry
    //! for this component must use this identifier as its `instanceId`.
    //!
    //! \param identifier: identifier passed to Os::Queue::create() for the dispatch queue
    void setMemAllocIdentifier(FwEnumStoreType identifier);

  protected:
    QueuedComponentBase(const char* name);  //!< Constructor
    virtual ~QueuedComponentBase();         //!< Destructor
    void init(FwEnumStoreType instance);    //!< initialization function
    Os::Queue m_queue;                      //!< queue object for active component
    Os::Queue::Status createQueue(FwSizeType depth, FwSizeType msgSize);
    virtual MsgDispatchStatus doDispatch() = 0;  //!< method to dispatch a single message in the queue.

    //!\brief dispatches all messages currently in the queue, returning status of the dispatch
    //!
    //! This method will dispatch once for each of the messages in the queue at the time of the call. It will continue
    //! to dispatch until all messages have been dispatched or a dispatch returns a status other than MSG_DISPATCH_OK.
    //! \return status of the dispatch
    MsgDispatchStatus dispatchAvailableMessages();
#if FW_OBJECT_TO_STRING == 1
    const char* getToStringFormatString() override;  //!< Format string for toString function
#endif
    FwSizeType getNumMsgsDropped();  //!< return number of messages dropped
    void incNumMsgDropped();         //!< increment the number of messages dropped
  private:
    //! number of messages dropped from full queue: incremented on sender threads, read on any thread
    std::atomic<FwSizeType> m_msgsDropped;
    FwEnumStoreType m_memIdentifier;  //!< memory allocation identifier set by setMemAllocIdentifier()
    bool m_customMemIdentifierSet;    //!< true when setMemAllocIdentifier() has been called
};

}  // namespace Fw
#endif

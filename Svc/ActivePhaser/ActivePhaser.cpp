// ======================================================================
// \title  ActivePhaser.cpp
// \author mstarch
// \brief  cpp file for ActivePhaser component implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "Svc/ActivePhaser/ActivePhaser.hpp"
#include <cstring>

namespace Svc {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

ActivePhaser ::ActivePhaser(const char* const compName)
    : ActivePhaserComponentBase(compName),
      m_cycle(0),
      m_ticks(0xFFFFFFFF),
      m_ticks_rollover(1),  // Start at 1. Will be multiplied by each context to find some common multiple.
      m_last_start_ticks(0),
      m_last_cycle_ticks(0),
      m_cycle_count(0) {
    (void)::memset(&m_state, 0, sizeof(m_state));  // Zero-out the whole configuration table
}

void ActivePhaser ::init(const FwSizeType queueDepth, const FwIndexType instance) {
    FW_ASSERT(queueDepth == 1, static_cast<FwAssertArgType>(
                                   queueDepth));  // Dependent on queue-depth of one to prevent a rush to catch up
    ActivePhaserComponentBase::init(1, instance);
}

void ActivePhaser ::configure(U32 cycle_ticks) {
    FW_ASSERT(cycle_ticks != 0);
    m_cycle = cycle_ticks;
}

void ActivePhaser ::register_phased(FwIndexType port, U32 length_ticks, U32 start_ticks, U32 userContext) {
    FW_ASSERT(m_cycle != 0);
    FW_ASSERT(m_state.used < MAX_CHILDREN, static_cast<FwAssertArgType>(m_state.used),
              static_cast<FwAssertArgType>(MAX_CHILDREN));
    // Additional checks when there are previous entries
    if (m_state.used > 0) {
        const PhaserStateEntry& previous = m_state.entries[m_state.used - 1];
        FW_ASSERT((previous.start_ticks + previous.length_ticks) <= start_ticks,
                  static_cast<FwAssertArgType>(m_state.used), static_cast<FwAssertArgType>(previous.start_ticks),
                  static_cast<FwAssertArgType>(start_ticks));  // Must start after previous entry
        FW_ASSERT(previous.start_ticks < start_ticks, static_cast<FwAssertArgType>(m_state.used),
                  static_cast<FwAssertArgType>(previous.start_ticks),
                  static_cast<FwAssertArgType>(start_ticks));  // Must start after previous entry
        // Calculate the next start position when DONT_CARE is specified.
        start_ticks = (start_ticks == DONT_CARE) ? previous.start_ticks + previous.length_ticks : start_ticks;
    }
    // If start_ticks is DONT_CARE and does not inherit from the end of the previous task,
    // which happens when registering the first task, set start_ticks to 0.
    start_ticks = (start_ticks == DONT_CARE) ? 0 : start_ticks;
    PhaserStateEntry& entry = m_state.entries[m_state.used];

    // Check assertions on the ports
    FW_ASSERT(port < getNum_PhaserMemberOut_OutputPorts(), static_cast<FwAssertArgType>(port));
    FW_ASSERT(isConnected_PhaserMemberOut_OutputPort(port), static_cast<FwAssertArgType>(port));
    FW_ASSERT(length_ticks <= m_cycle, static_cast<FwAssertArgType>(length_ticks),
              static_cast<FwAssertArgType>(m_cycle));
    FW_ASSERT(start_ticks <= m_cycle - length_ticks, static_cast<FwAssertArgType>(start_ticks),
              static_cast<FwAssertArgType>(length_ticks), static_cast<FwAssertArgType>(m_cycle));
    FW_ASSERT(userContext > m_cycle, static_cast<FwAssertArgType>(userContext), static_cast<FwAssertArgType>(m_cycle));

    entry.port = port;
    entry.start_ticks = start_ticks;
    entry.length_ticks = length_ticks;
    // By default, userContext is DONT_CARE, which means the context type is SEQUENTIAL
    // and a port's context value by default increments every time it is registered.
    // If a value is given to userContext, the context type becomes COUNT, and
    // entry.context represents the ratio between userContext and the phaser cycle.
    // userContext must be greater than the phaser cycle.
    // Example: If userContext == 2000 and m_cycle == 100, then entry.context == 20 while contextType == COUNT.
    entry.context = (userContext != DONT_CARE) ? userContext / m_cycle : getNextContext(port);
    // Update some common multiple of all contexts
    if (userContext != DONT_CARE) {
        // Check for overflow before multiply
        FW_ASSERT(std::numeric_limits<U32>::max() / m_ticks_rollover >= entry.context);
        m_ticks_rollover *= entry.context;
    }

    entry.contextType = (userContext != DONT_CARE) ? PhaserContextType::COUNT : PhaserContextType::SEQUENTIAL;
    entry.started = false;
    m_state.used += 1;
}

ActivePhaser ::~ActivePhaser() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void ActivePhaser ::CycleIn_handler(FwIndexType portNum, Os::RawTime& cycleStart) {
    this->Tick_internalInterfaceInvoke();
}

void ActivePhaser ::CycleIn_preMsgHook(FwIndexType portNum, Os::RawTime& cycleStart) {
    // Runs on the caller's thread before the queue drops a cycle, so every cycle is counted
    m_lock.lock();
    m_ticks += 1;
    m_lock.unLock();
}

// ----------------------------------------------------------------------
// Handler implementations for user-defined internal interfaces
// ----------------------------------------------------------------------

void ActivePhaser ::Tick_internalInterfaceHandler() {
    FW_ASSERT(m_state.current <= m_state.used, static_cast<FwAssertArgType>(m_state.current),
              static_cast<FwAssertArgType>(m_state.used));
    m_lock.lock();
    U32 full_ticks = m_ticks;
    m_lock.unLock();

    // If the cycle is over, wait for the cycle to end before restarting
    if ((this->timeInCycle(full_ticks) >= m_cycle) && (m_state.current == m_state.used)) {
        m_last_cycle_ticks = full_ticks;
        // Increment cycle count modulo some common factor of all contexts
        FW_ASSERT(m_ticks_rollover != 0);
        m_cycle_count = (m_cycle_count + 1) % m_ticks_rollover;
        m_state.current = 0;  // Back to processing the first task.
    }
    // Run the next child if the finishing child wast not late
    if (finishChild(full_ticks) != ActivePhaser::FinishStatus::LATE) {
        startChild(full_ticks);
    }
}

ActivePhaser::FinishStatus ActivePhaser ::finishChild(U32 full_ticks) {
    // Guard against finishing improperly
    if ((m_state.current >= m_state.used) || (not m_state.entries[m_state.current].started)) {
        return ActivePhaser::FinishStatus::UNKNOWN;
    }
    // Only reachable here when current has not reached used
    // and the current task was previously marked started.
    // Now the task can be marked as done and the next task
    // can be launched.
    PhaserStateEntry& entry = m_state.entries[(m_state.current % m_state.used)];
    const U32 execution_time = full_ticks - m_last_start_ticks;
    const U32 expected_time = entry.length_ticks;

    // Mark entry as done
    entry.started = false;
    // Increment the current task index if it has not reached used, i.e., the max index registered.
    m_state.current = (m_state.current == m_state.used) ? m_state.used : (m_state.current + 1);
    // Check for overrun in timing. If a deadline violation is detected report this child as LATE
    if (execution_time > expected_time) {
        this->log_WARNING_HI_MissedDeadline(entry.port, entry.start_ticks, entry.length_ticks,
                                            (execution_time - expected_time));
        return ActivePhaser::FinishStatus::LATE;
    }
    // If no overrun, proceed with the next child task.
    return ActivePhaser::FinishStatus::ON_TIME;
}

void ActivePhaser ::startChild(U32 full_ticks) {
    // Guard against starting improperly
    if ((m_state.current >= m_state.used)  // Invalid. Current index surpasses the indices of registered tasks.
        || (m_state.entries[m_state.current].start_ticks >
            timeInCycle(full_ticks))                  // Current time has not reached the intended start time.
        || m_state.entries[m_state.current].started)  // The current child task has already started.
    {
        return;
    }
    PhaserStateEntry& entry = m_state.entries[(m_state.current % m_state.used)];
    // If context type is SEQUENTIAL, entry.context stores the registration index of this port among the entries
    // registered to the same port, fixed at registration time. If context type is COUNT, entry.context stores the
    // number of phaser cycles elapsed within a user-specified time window.
    U32 context = entry.context;
    if (entry.contextType != SEQUENTIAL) {
        FW_ASSERT(entry.context != 0, static_cast<FwAssertArgType>(entry.port));
        context = m_cycle_count % entry.context;
    }
    entry.started = true;
    m_last_start_ticks = full_ticks;
    this->PhaserMemberOut_out(entry.port, context);
}

U32 ActivePhaser ::getNextContext(FwIndexType port) {
    U32 context = 0;
    // Linear search to see if the entry's port matches the target port,
    // if so, increment the context.
    // Unlikely to overflow because this happens during registration.
    for (U32 i = 0; i < m_state.used; i++) {
        if (m_state.entries[i].port == port) {
            context = m_state.entries[i].context + 1;
        }
    }
    return context;
}

U32 ActivePhaser ::timeInCycle(U32 full_ticks) {
    return (full_ticks - m_last_cycle_ticks);
}

}  // namespace Svc

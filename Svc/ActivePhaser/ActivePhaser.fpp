module Svc {
    @ A rate group active component that schedules output port calls at pre-defined start times
    active component ActivePhaser {

        # ----------------------------------------------------------------------
        # General Ports
        # ----------------------------------------------------------------------

        @ The rate group cycle input. Every cycle is counted when it arrives. A cycle arriving
        @ while the queue is full is dropped silently and by design: unlike ActiveRateGroup,
        @ ActivePhaser reports no cycle-slip event or channel. A child that blocks the thread
        @ across several cycles is reported by MissedDeadline once it returns.
        async input port CycleIn: Svc.Cycle drop

        @ Scheduler output port to rate group members
        output port PhaserMemberOut: [ActiveRateGroupOutputPorts] Sched

        @ An internal port for sending data of type T. Dropped ticks are silent by design; see
        @ the note on CycleIn.
        internal port Tick drop

        # ----------------------------------------------------------------------
        # Events
        # ----------------------------------------------------------------------

        @ Warning event that rate group has had a missed deadline
        event MissedDeadline(
                                p: FwIndexType @< Port that is delayed
                                start: U32 @< Start of execution window in ticks from the start of the cycle
                                length: U32 @< Length of the execution window in ticks
                                ticks: U32 @< Time in ticks the deadline was late
                            ) \
          severity warning high \
          id 0 \
          format "Port {} schedule at {} for {} ticks was long by {} ticks" \
          throttle 5

        # ----------------------------------------------------------------------
        # Special ports
        # ----------------------------------------------------------------------
        
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut

        @ Port for sending telemetry channels to downlink
        telemetry port tlmOut

    }
}
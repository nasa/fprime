module Svc {
  @ A component for storing telemetry
  active component TlmChan {
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Events
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

      @Epoch Processing cap reached; one or more telemetry entries were deferred this cycle
    event TlmChanEpochProcessingCapReached(
        numDeferred: U32 @< Entries skipped (dropped) this invocation
        numTimesDeferredCountReached: U32 @< Cumulative invocations where cap was reached
    ) severity warning high \
    format "TlmChan epoch processing cap reached: {} entries deferred (cumulative: {})" \
    throttle 5

    @ Hash bucket pool is exhausted; the new telemetry channel was dropped
    event TlmChanBucketPoolExhausted(
        Id: FwChanIdType @< The telemetry ID that could not be stored
    ) severity warning high \
    format "TlmChan bucket pool exhausted: dropping new telemetry ID 0x{x}" \
    throttle 10

    @ Event throttling was cleared by command
    event TlmChanEventThrottleCleared \
    severity activity high \
    format "Event throttling cleared"

    @ A telemetry value does not fit in a telemetry packet; the value was dropped
    event TlmChanValueTooLarge(
        Id: FwChanIdType @< The telemetry ID whose value was dropped
        valueSize: FwSizeType @< Size of the dropped value in bytes
    ) severity warning high \
    format "TlmChan dropped telemetry ID 0x{x}: {} byte value does not fit in a telemetry packet" \
    throttle 10

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Commands
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

    @ Clear event throttling
    async command CLEAR_EVENT_THROTTLE

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Ports
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

    @ Guarded port for receiving telemetry values
    guarded input port TlmRecv: Fw.Tlm

    @ Guarded port for returning telemetry values by reference
    guarded input port TlmGet: Fw.TlmGet

    @ Run port for starting packet send cycle
    async input port Run: Svc.Sched

    @ Packet send port
    output port PktSend: Fw.Com

    @ Ping input port
    async input port pingIn: Svc.Ping drop

    @ Ping output port
    output port pingOut: Svc.Ping

    @ A port for getting the time
    time get port timeCaller

    @ Event port for emitting events
    event port eventOut

    @ Event port for emitting text events
    text event port eventOutText

    @ Command receive port
    command recv port cmdIn

    @ Command registration port
    command reg port cmdRegOut

    @ Command response port
    command resp port cmdResponseOut
  }
}

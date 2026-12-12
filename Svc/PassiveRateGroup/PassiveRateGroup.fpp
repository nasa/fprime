module Svc {

  @ A rate group passive component with input and output scheduler ports
  passive component PassiveRateGroup {

    @ The rate group cycle input
    sync input port CycleIn: Cycle

    @ Scheduler output port to rate group members
    output port RateGroupMemberOut: [PassiveRateGroupOutputPorts] Sched

    @ Max execution time of rate group cycle in microseconds
    telemetry MaxCycleTime: U32 update on change format "{} us"

    @ Execution time of current cycle in microseconds
    telemetry CycleTime: U32 format "{} us"

    @ Count of number of cycles
    telemetry CycleCount: U32

    @ Count of cycle slips: CycleIn invoked while the previous cycle was still executing
    telemetry CycleSlips: U32 update on change

    array CycleTime = [PassiveRateGroupOutputPorts] U32 default 0
    @ Execution time of each output port call in the current cycle, in microseconds
    telemetry PortCycleTime: CycleTime

    @ High water marks for port cycle times in microseconds
    telemetry PortCycleTimeHWM: CycleTime update on change

    @ Clear max cycle time and port cycle time high water marks (cycle count is not cleared)
    sync command CLEAR_STATISTICS

    # Standard ports
    @ A port for getting the time
    time get port Time

    @ A port for emitting telemetry
    telemetry port Tlm

    @ Port for receiving commands
    command recv port CmdDisp

    @ Port for sending command responses
    command resp port CmdStatus

    @ Port for sending command registration requests
    command reg port CmdReg

  }

}

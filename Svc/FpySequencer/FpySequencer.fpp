module Svc {
    @ Dispatches command sequences to available command sequencers
    active component FpySequencer {

        enum GoalState : U8 {
            RUNNING
            VALID
            IDLE
        }

        enum FileReadStage : U8 {
            HEADER
            BODY
            FOOTER
        }

        include "FpySequencerCommands.fppi"
        include "FpySequencerTelemetry.fppi"
        include "FpySequencerEvents.fppi"
        include "FpySequencerStateMachine.fppi"
        include "FpySequencerDirectives.fppi"
        include "FpySequencerParams.fppi"

        # sm signals have highest priority besides ping
        state machine instance sequencer: SequencerStateMachine priority 9 assert

        @ output port for commands from the seq
        output port cmdOut: Fw.Com

        @ responses back from commands from the seq
        # cmd responses have lower prio than sm sigs, cmds and ping
        async input port cmdResponseIn: Fw.CmdResponse priority 5 assert

        @ Ping in port
        # TODO should ping have highest prio? or lowest?
        async input port pingIn: Svc.Ping priority 10 drop

        @ port to trigger a wakeup or timeout check. increase frequency
        @ to increase temporal resolution of sequencer
        sync input port checkTimers: Svc.Sched

        @ internal port that performs the checkTimers work on the component thread.
        @ at most one message from this port is on the queue at a time
        # timer check has lower prio than sm sigs, cmds, cmd resp and ping
        internal port checkTimersInternal priority 4 assert

        @ port to write all telemetry
        sync input port tlmWrite: Svc.Sched

        @ internal port that performs the tlmWrite work on the component thread.
        @ at most one message from this port is on the queue at a time
        # least important, lowest prio
        internal port tlmWriteInternal priority 1 hook

        @ port for requests to run sequences
        # same priority as RUN cmd
        async input port seqRunIn: Svc.CmdSeqIn priority 7 assert

        @ port for requesting to cancel the currently running sequence
        # same priority as CANCEL cmd
        async input port seqCancelIn: Svc.CmdSeqCancel priority 8 assert

        @ called when a sequence begins running
        output port seqStartOut: Svc.CmdSeqIn

        @ called when a sequence finishes running, either successfully or not
        @ also called with EXECUTION_ERROR when a seqRunIn request is rejected
        output port seqDoneOut: Fw.CmdResponse

        @ Ping out port
        output port pingOut: Svc.Ping

        @ port for getting telemetry channel values and storing them in sequence serRegs
        output port getTlmChan: Fw.TlmGet

        @ port for getting param values and storing them in sequence serRegs
        output port getParam: Fw.PrmGet

        @ Output ports for popping serializable data from stack to downstream components
        output port serialOut: [Svc.Fpy.SerialPortIndex.MAX_SERIAL_PORTS] serial

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending command registrations
        command reg port cmdRegOut

        @ Port for receiving commands
        command recv port cmdIn

        @ Port for sending command responses
        command resp port cmdResponseOut

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut

        @ Port for sending telemetry channels to downlink
        telemetry port tlmOut

        param get port prmGet

        param set port prmSet

    }
}

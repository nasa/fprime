module Svc {
    @ An enumeration of queue data types
    enum QueueType : U8 { COM_QUEUE, BUFFER_QUEUE }

    @ Array of queue depths for Fw::Com types
    array ComQueueDepth = [ComQueueComPorts] U32

    @ Array of queue depths for Fw::Buffer types
    array BuffQueueDepth = [ComQueueBufferPorts] U32

    @ Per-port counts of async ingress drops for Fw::ComBuffer
    array ComQueueIngressDrops = [ComQueueComPorts] U32

    @ Per-port counts of async ingress drops for Fw::Buffer
    array BuffQueueIngressDrops = [ComQueueBufferPorts] U32

    @ Per-port counts of managed queue overflow drops for Fw::ComBuffer
    array ComQueueManagedDrops = [ComQueueComPorts] U32

    @ Per-port counts of managed queue overflow drops for Fw::Buffer
    array BuffQueueManagedDrops = [ComQueueBufferPorts] U32

    @ Component used to queue buffer types
    active component ComQueue {

      # ----------------------------------------------------------------------
      # General ports
      # ----------------------------------------------------------------------

      @ Port for emitting data ready to be sent
      output port dataOut: Svc.ComDataWithContext

      @ Port for receiving the status signal
      async input port comStatusIn: Fw.SuccessCondition

      @ Port array for receiving Fw::ComBuffers
      async input port comPacketQueueIn: [ComQueueComPorts] Fw.Com hook

      @ Port array for receiving Fw::Buffers
      async input port bufferQueueIn: [ComQueueBufferPorts] Fw.BufferSend hook

      @ Port array for returning ownership of Fw::Buffer to its original sender
      output port bufferReturnOut: [ComQueueBufferPorts] Fw.BufferSend

      @ Port for receiving Fw::Buffer whose ownership needs to be handed back
      sync input port dataReturnIn: Svc.ComDataWithContext

      @ Port for scheduling telemetry output
      sync input port run: Svc.Sched

      @ Internal port that performs the run work on the component thread
      internal port runInternal hook

      # ----------------------------------------------------------------------
      # Special ports
      # ----------------------------------------------------------------------

      @ Command receive port
      command recv port CmdDisp

      @ Command registration port
      command reg port CmdReg

      @ Command response port
      command resp port CmdStatus

      @ Port for emitting events
      event port Log

      @ Port for emitting text events
      text event port LogText

      @ Port for getting the time
      time get port Time

      @ Port for emitting telemetry
      telemetry port Tlm

      @ Port for getting parameter values
      param get port prmGetOut

      @ Port for setting parameter values
      param set port prmSetOut

      # ----------------------------------------------------------------------
      # Parameters
      # ----------------------------------------------------------------------

      @ ENABLED to queue incoming data, DISABLED to drop it. While disabled, all incoming data is dropped without
      @ overflow events; buffers requiring ownership return are returned via the bufferReturnOut port.
      param ENABLED: Fw.Enabled default Fw.Enabled.ENABLED

      include "ComQueueCommands.fppi"
      include "ComQueueEvents.fppi"
      include "ComQueueTelemetry.fppi"
    }
}

@ Signal Generator Settings
async command Settings(
                                  Frequency: U32 @< Signal frequency in Hz when schedIn runs at the 25 Hz sample frequency; the produced frequency is Frequency x schedIn rate / 25
                                  Amplitude: F32
                                  Phase: F32 @< Phase offset as a fraction of a cycle (1.0 is one full period)
                                  SigType: Ref.SignalType
                                ) \
  opcode 0x00

@ Toggle Signal Generator On/Off.
async command Toggle \
  opcode 1

@ Skip next sample
async command Skip \
  opcode 2

enum DpReqType {
    IMMEDIATE
    ASYNC
}


@ Signal Generator Settings
async command Dp(
                   reqType: DpReqType
                   records: U32
                   $priority: U32
                  ) \
  opcode 3


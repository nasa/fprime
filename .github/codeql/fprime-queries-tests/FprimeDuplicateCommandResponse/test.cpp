typedef unsigned int U32;
typedef unsigned int FwOpcodeType;

namespace Fw {
struct CmdResponse {
    enum T { OK, VALIDATION_ERROR, EXECUTION_ERROR };
    CmdResponse(T value) : e(value) {}
    T e;
};
}  // namespace Fw

class Component {
  public:
    void MISSING_RETURN_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void RETURNS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void ELSE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void SWITCH_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void FALLTHROUGH_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void LOOP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void LOOP_RETURNS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void NESTED_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void UNCONDITIONAL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void SINGLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void CANCEL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value);
    void respondToWaiting(Fw::CmdResponse response);

  private:
    FwOpcodeType m_opCode;
    U32 m_cmdSeq;
    U32 m_pending;
    bool dequeue(FwOpcodeType& opCode, U32& cmdSeq);
    void cmdResponse_out(FwOpcodeType opCode, U32 cmdSeq, Fw::CmdResponse response);
    void process(U32 value);
};

// Violation of cpp/fprime/duplicate-command-response: the failure branch does
// not return, so the command is answered a second time.
void Component::MISSING_RETURN_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
    }
    this->process(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: the failure branch returns.
void Component::RETURNS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    this->process(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: the two responses are on mutually exclusive branches.
void Component::ELSE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
    } else {
        this->process(value);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    }
}

// Compliant: one response per case, each case breaks.
void Component::SWITCH_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    switch (value) {
        case 0:
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
            break;
        case 1:
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
            break;
        default:
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
            break;
    }
}

// Violation: case 0 falls through into the response of case 1.
void Component::FALLTHROUGH_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    switch (value) {
        case 0:
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
        case 1:
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
            break;
        default:
            break;
    }
}

// Violation: a response inside a loop can execute on every iteration.
void Component::LOOP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    for (U32 i = 0; i < value; i++) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    }
}

// Compliant: each response in the loop leaves the function.
void Component::LOOP_RETURNS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    for (U32 i = 0; i < value; i++) {
        if (i == 7) {
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
            return;
        }
        this->process(i);
    }
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Violation: only the inner failure returns; the outer one runs on.
void Component::NESTED_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        if (value > 200) {
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
            return;
        }
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Violation: two unconditional responses.
void Component::UNCONDITIONAL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    this->process(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: a single response.
void Component::SINGLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    this->process(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: the first response answers a different, stored command.
void Component::CANCEL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    if (this->m_pending > 0) {
        this->m_pending = 0;
        this->cmdResponse_out(this->m_opCode, this->m_cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
    this->process(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: each iteration answers a different queued command.
void Component::respondToWaiting(Fw::CmdResponse response) {
    FwOpcodeType opCode = 0;
    U32 cmdSeq = 0;
    for (U32 i = 0; i < 4; i++) {
        if (not this->dequeue(opCode, cmdSeq)) {
            break;
        }
        this->cmdResponse_out(opCode, cmdSeq, response);
    }
}

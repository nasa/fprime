namespace Fw {
void SwAssert(int line);
}
#define FW_ASSERT(cond) ((cond) ? static_cast<void>(0) : Fw::SwAssert(__LINE__))

typedef unsigned int U32;

// Violation of cpp/fprime/jpl-c/use-of-assertions-density (JPL Rule 16):
// a function of more than 10 lines with no assertion, that does not report
// errors through a status/bool return or a WARNING/FATAL event.
void longFunctionWithoutAssert(U32 input) {
    U32 a = input + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    U32 e = d + 5;
    U32 f = e * 6;
    U32 g = f + 7;
    U32 h = g * 8;
    U32 i = h + 9;
    U32 j = i * 10;
    U32 k = j + 11;
    static_cast<void>(k);
}

// Compliant: a long function containing an FW_ASSERT.
void longFunctionWithAssert(U32 input) {
    FW_ASSERT(input < 100);
    U32 a = input + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    U32 e = d + 5;
    U32 f = e * 6;
    U32 g = f + 7;
    U32 h = g * 8;
    U32 i = h + 9;
    U32 j = i * 10;
    U32 k = j + 11;
    static_cast<void>(k);
}

namespace Fw {
struct CmdResponse {
    enum T { OK, VALIDATION_ERROR, EXECUTION_ERROR };
    CmdResponse(T value) : e(value) {}
    T e;
};
}  // namespace Fw

class Commanded {
  public:
    void REJECTING_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void NOMINAL_ONLY_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void COMPUTED_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void CONDITIONAL_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void USED_AFTER_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void TIDY_UP_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);
    void NO_RETURN_cmdHandler(U32 opCode, U32 cmdSeq, U32 value);

  private:
    void cmdResponse_out(U32 opCode, U32 cmdSeq, Fw::CmdResponse response);
    Fw::CmdResponse apply(U32 value);
    U32 m_value;
};

// Compliant: the handler validates its argument and rejects the command, the
// command handler's form of a status return.
void Commanded::REJECTING_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    this->m_value = d;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Violation: a handler that can only answer OK checks nothing.
void Commanded::NOMINAL_ONLY_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    U32 e = d + 5;
    U32 f = e * 6;
    U32 g = f + 7;
    U32 h = g * 8;
    this->m_value = h;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Compliant: the response is computed by a helper that can reject.
void Commanded::COMPUTED_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    U32 e = d + 5;
    U32 f = e * 6;
    U32 g = f + 7;
    U32 h = g * 8;
    this->cmdResponse_out(opCode, cmdSeq, this->apply(h));
}

// Compliant: one response whose value can be a failure.
void Commanded::CONDITIONAL_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    U32 e = d + 5;
    U32 f = e * 6;
    U32 g = f + 7;
    this->m_value = g;
    this->cmdResponse_out(opCode, cmdSeq, (value > 100) ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
}

// Violation: the rejected value is used between the failure response and the
// return, so the rejection does not protect the handler.
void Commanded::USED_AFTER_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        this->m_value = value;
        return;
    }
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    this->m_value = c;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Violation: work between the failure response and the return. The response
// is a binding check only when the function exits right after it.
void Commanded::TIDY_UP_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        this->m_value = 0;
        return;
    }
    U32 a = value + 1;
    U32 b = a * 2;
    U32 c = b + 3;
    this->m_value = c;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// Violation: the failure branch does not return, so the handler carries on.
void Commanded::NO_RETURN_cmdHandler(U32 opCode, U32 cmdSeq, U32 value) {
    if (value > 100) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
    }
    U32 a = 1;
    U32 b = a * 2;
    U32 c = b + 3;
    U32 d = c * 4;
    this->m_value = d;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

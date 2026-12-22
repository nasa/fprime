/**
 * @name Command answered twice on one path
 * @description A command must be answered exactly once. A command response
 *              that can execute after another one in the same function
 *              (typically a missing `return` after a failure response)
 *              answers the command twice. Only responses to the command the
 *              function was invoked for are compared (opcode and sequence
 *              number taken from the function's own parameters), so answering
 *              a different, stored command on the same path is not reported.
 * @kind problem
 * @id cpp/fprime/duplicate-command-response
 * @problem.severity warning
 * @tags correctness
 *       reliability
 *       external/jpl
 */

import cpp

/** A call that sends a command response. */
class CmdResponseCall extends FunctionCall {
  CmdResponseCall() { this.getTarget().getName() = "cmdResponse_out" }

  /**
   * Holds if this call answers the command identified by the parameters
   * `opCode` and `cmdSeq` of its enclosing function.
   */
  predicate answers(Parameter opCode, Parameter cmdSeq) {
    opCode = this.getEnclosingFunction().getAParameter() and
    cmdSeq = this.getEnclosingFunction().getAParameter() and
    this.getArgument(0).(VariableAccess).getTarget() = opCode and
    this.getArgument(1).(VariableAccess).getTarget() = cmdSeq
  }
}

/** Holds if `second` can execute after `first` in one pass through their function. */
predicate respondsAgain(CmdResponseCall first, CmdResponseCall second) {
  exists(Parameter opCode, Parameter cmdSeq |
    first.answers(opCode, cmdSeq) and second.answers(opCode, cmdSeq)
  ) and
  second = first.getASuccessor+()
}

from CmdResponseCall second, CmdResponseCall first, Function f
where
  f = second.getEnclosingFunction() and
  // Macro expansions are not visible in uninstantiated template bodies; the
  // instantiations are analyzed instead.
  not f.isFromUninstantiatedTemplate(_) and
  first =
    min(CmdResponseCall c |
      respondsAgain(c, second)
    |
      c order by c.getLocation().getStartLine(), c.getLocation().getStartColumn()
    )
select second,
  "This command response in " + f.getName() + " can execute after $@ on the same path.", first,
  "an earlier command response"

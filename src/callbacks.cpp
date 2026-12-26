// Copyright © 2026 Paweł Król

#include "cbmtest/callbacks.h"

#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/log.h"
#include "cbmtest/opcode.h"
#include "cbmtest/symname.h"

bool ignore_stack_underflow(cbmprog& program, const OpCode& opcode) {
  return dynamic_cast<const SymName_RTS *>(&opcode) != nullptr && program.call_stack().size() == 1;
}

InsnStatus update_program_status(OpCode& opcode, cbmprog& program) {
  IterableStack<stack_frame>& call_stack = program.call_stack();

  CPURegs& Regs = GetRegs();

  /* Opcode $20: JSR */
  if (dynamic_cast<SymName_JSR *>(&opcode)) {
    stack_frame& last_frame = call_stack.top();
    last_frame.current_address = opcode.pc();

    stack_frame next_frame = {
      .function_name = opcode.argLabel(program.labels()).transform([](std::string_view sv) {
        return std::string{sv};
      }),
      .function_address = opcode.argWord(),
      .current_address = Regs.PC,
    };
    program.call_stack().push(next_frame);
    return InsnStatus::None;
  /* Opcode $60: RTS */
  } else if (dynamic_cast<SymName_RTS *>(&opcode)) {
    call_stack.pop();
    if (call_stack.empty()) {
      return InsnStatus::Exit;
    }

    stack_frame& last_frame = call_stack.top();
    last_frame.current_address = Regs.PC;
  } else {
    stack_frame& last_frame = call_stack.top();
    last_frame.current_address = Regs.PC;
  }

  return InsnStatus::None;
}

ExecuteInsnCallback<bool> before_execute(cbmprog& program, std::ostringstream *log) {
  return [log, &program](OpCode& opcode) -> bool {
    if (log != nullptr) {
      log_instruction(opcode, log, program.labels());
    }
    // Return true if we want to ignore stack underflow error at the end of the program execution:
    if (ignore_stack_underflow(program, opcode)) {
      return true;
    }
    return false;
  };
}

ExecuteInsnCallback<InsnStatus> after_execute(cbmprog& program, std::ostringstream *log) {
  return [log, &program](OpCode& opcode) -> InsnStatus {
    if (log != nullptr) {
      // Do not log registers at the end of the program execution, as they will be wrong due to stack underflow:
      if (!ignore_stack_underflow(program, opcode)) {
        log_registers(log);
      }
    }

    return update_program_status(opcode, program);
  };
}

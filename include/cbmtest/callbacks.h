// Copyright © 2026 Paweł Król

#pragma once

#include <sstream>

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/opcode.h"

ExecuteInsnCallback<InsnStatus> after_execute(cbmprog& program, std::ostringstream *log);

ExecuteInsnCallback<bool> before_execute(cbmprog& program, std::ostringstream *log);

InsnStatus update_program_status(OpCode& opcode, cbmprog& program);

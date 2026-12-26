// Copyright © 2026 Paweł Król

#pragma once

#include <sstream>

#include "cbmtest/cbmtypes.h"
#include "cbmtest/opcode.h"

void log_instruction(OpCode& opcode, std::ostringstream *log, program_labels& labels);

void log_registers(std::ostringstream *log);

void write_log(const char *file, std::ostringstream& log);

// Copyright © 2026 Paweł Król

#pragma once

#include <cstdint>

#include <sstream>
#include <string>

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/cbmsim.h"
#include "cbmtest/watchpoint.h"

// Show the function call stack:
std::string backtrace(cbmsim& simulator);

// Place a breakpoint at the start of the given function:
bool breakpoint(cbmsim& simulator, const char *function_name);

// Place a breakpoint at the given memory address:
bool breakpoint(cbmsim& simulator, uint16_t address);

// Evaluate a custom breakpoint callback at every step:
bool breakpoint(cbmsim& simulator, const CustomBreakpoint& callback);

// Call the function:
void call(
    cbmsim& simulator,
    const char *function_name,
    std::ostringstream *log = nullptr,
    uint64_t max_cycles = unlimited_cycles);

// Remove the breakpoint on the given function:
void clear(cbmsim& simulator, const char *function_name);

// Remove the breakpoint on the given memory address:
void clear(cbmsim& simulator, uint16_t address);

// Continue the program after being stopped by a breakpoint:
void cont(cbmsim& simulator, std::ostringstream *log = nullptr);

// Execute the rest of the current function:
void finish(cbmsim& simulator, std::ostringstream *log = nullptr);

// Execute the current source line and move it to the next
// one (skip over any function calls):
void next(cbmsim& simulator, std::ostringstream *log = nullptr);

// Execute the current source line and move it to the next
// one (step into any function calls):
InsnStatus step(cbmsim& simulator, std::ostringstream *log = nullptr);

// Run the program:
void run(cbmsim& simulator, uint16_t start, std::ostringstream *log = nullptr, uint64_t max_cycles = unlimited_cycles);

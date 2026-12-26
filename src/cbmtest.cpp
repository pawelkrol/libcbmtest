// Copyright © 2026 Paweł Król

#include "cbmtest/cbmtest.h"

#include <cstddef>
#include <cstdint>

#include <format>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include <boost/filesystem/path.hpp>

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/cbmsim.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/fileutils.h"
#include "cbmtest/memory.h"
#include "cbmtest/watchpoint.h"

namespace fs = boost::filesystem;

namespace {

void run(cbmsim& simulator, uint64_t max_cycles, std::ostringstream *log) {
  simulator.run(max_cycles, log);
}

void init_call_stack(cbmprog& program, std::string function_name, uint16_t function_address) {
  program.init_call_stack();

  stack_frame initial_frame = {
    .function_name = function_name,
    .function_address = function_address,
    .current_address = function_address,
  };

  program.call_stack().push(initial_frame);
}

void call(cbmsim& simulator, program_labels::iterator function, std::ostringstream *log, uint64_t max_cycles) {
  cbmprog& program = simulator.program();

  std::string function_name = function->first;
  uint16_t function_address = function->second;

  init_call_stack(program, function_name, function_address);

  run(simulator, max_cycles, log);
}

}  // anonymous namespace

std::string backtrace(cbmsim& simulator) {
  cbmprog& program = simulator.program();

  std::string trace{};

  IterableStack<stack_frame>& call_stack = program.call_stack();
  std::size_t frame_index = 0;

  for (const auto& frame : call_stack) {
    trace += std::format(
        "#{:<2} ${:04X} in {:s} ()\n",
        frame_index++,
        frame.current_address,
        frame.function_name.value_or("??"));
  }

  return trace;
}

bool breakpoint(cbmsim& simulator, const char *function_name) {
  cbmprog& program = simulator.program();

  std::optional<program_labels::iterator> function = program.has_label(function_name);

  if (!function.has_value()) {
    return false;
  }

  program.watchpoints().set_watchpoint(function.value());
  std::string message = std::format("Breakpoint {:d} ({}) pending\n",
      program.watchpoints().size(), function_name);
  std::cerr << message;
  return true;
}

bool breakpoint(cbmsim& simulator, uint16_t address) {
  cbmprog& program = simulator.program();
  std::optional<std::string_view> label = program.has_label(address);
  std::string label_text("");
  if (label.has_value()) {
    label_text = std::format(" ({:s}) pending", label.value());
  } else {
    label_text = std::format(" at ${:04X}", address);
  }
  program.watchpoints().set_watchpoint(address, label);
  std::string message = std::format("Breakpoint {:d}{:s}\n",
      program.watchpoints().size(), label_text);
  std::cerr << message;
  return true;
}

bool breakpoint(cbmsim& simulator, const CustomBreakpoint& callback) {
  cbmprog& program = simulator.program();
  program.watchpoints().set_custom_watchpoint(callback);
  std::string message = std::format("Custom breakpoint {:d} pending\n",
      program.watchpoints().size());
  return true;
}

void call(cbmsim& simulator, const char *function_name, std::ostringstream *log, uint64_t max_cycles) {
  cbmprog& program = simulator.program();
  call(simulator, program.has_label(function_name).value(), log, max_cycles);
}

void clear(cbmsim& simulator, const char *function_name) {
  cbmprog& program = simulator.program();
  std::optional<uint64_t> watchpoint_index = program.watchpoints().clear_watchpoint(function_name);
  if (watchpoint_index.has_value()) {
    std::cerr << std::format("Deleted breakpoint {:d}\n", watchpoint_index.value() + 1);
  } else {
    if (program.has_label(function_name).has_value()) {
      std::cerr << std::format("❌ No breakpoint at {}\n", function_name);
    } else {
      std::cerr << std::format("❌ Label \"{}\" not defined\n", function_name);
    }
  }
}

void clear(cbmsim& simulator, uint16_t address) {
  cbmprog& program = simulator.program();
  std::optional<uint64_t> watchpoint_index = program.watchpoints().clear_watchpoint(address);
  if (watchpoint_index.has_value()) {
    std::cerr << std::format("Deleted breakpoint {:d}\n", watchpoint_index.value() + 1);
  } else {
    std::cerr << std::format("❌ No breakpoint at ${:04X}\n", address);
  }
}

void cont(cbmsim& simulator, std::ostringstream *log) {
  std::cerr << "Continuing.\n";
  simulator.step(log);
  simulator.execute(log);
}

void finish(cbmsim& simulator, std::ostringstream *log) {
  cbmprog& program = simulator.program();

  IterableStack<stack_frame>& call_stack = program.call_stack();

  if (call_stack.empty()) {
    return;
  }

  std::size_t stack_depth = call_stack.size() - 1;
  program.watchpoints().set_finish_watchpoint(stack_depth);

  simulator.step(log);
  simulator.execute(log);
  program.watchpoints().clear_finish_watchpoint();
}

void next(cbmsim& simulator, std::ostringstream *log) {
  cbmprog& program = simulator.program();
  IterableStack<stack_frame>& call_stack = simulator.program().call_stack();
  std::cerr << std::format(
      "Single stepping until exit from function {:s}\n",
      call_stack.top().function_name.value_or("??"));
  CPURegs& Regs = GetRegs();
  unsigned char opc = MemReadByte(Regs.PC);
  uint8_t stack_pointer = Regs.SP;
  simulator.step(log);
  /* Opcode $20: JSR */
  if (opc == 0x20 && stack_pointer > Regs.SP) {
    program.watchpoints().set_stack_watchpoint(stack_pointer);
    simulator.execute(log);
    program.watchpoints().clear_stack_watchpoint();
  }
}

InsnStatus step(cbmsim& simulator, std::ostringstream *log) {
  IterableStack<stack_frame>& call_stack = simulator.program().call_stack();
  std::cerr << std::format(
      "Single stepping until exit from function {:s}\n",
      call_stack.top().function_name.value_or("??"));
  InsnStatus status = simulator.step(log);
  return status;
}

void run(cbmsim& simulator, uint16_t start, std::ostringstream *log, uint64_t max_cycles) {
  cbmprog& program = simulator.program();

  init_call_stack(program, "main", start);

  std::string full_path = file_path(fs::path(program.file_name()));

  std::cerr << std::format("Starting program: {:s}\n", full_path);

  run(simulator, max_cycles, log);
}

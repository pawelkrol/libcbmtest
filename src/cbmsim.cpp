// Copyright © 2026 Paweł Król

#include "cbmtest/cbmsim.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <algorithm>
#include <charconv>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

#include "cbmtest/6502.h"
#include "cbmtest/callbacks.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/fileutils.h"
#include "cbmtest/memory.h"
#include "cbmtest/watchpoint.h"

namespace {

std::tuple<std::unique_ptr<std::byte[]>, uint16_t> extract_program_data(
    std::byte *program_data,
    std::size_t program_size) {
  std::span<std::byte> view{program_data, program_size};

  // Handle empty/truncated buffer:
  if (view.size() < 2) {
    fail(std::string("Empty program file"));
  }

  // Extract the first 2 bytes safely (avoids strict aliasing/alignment UB):
  uint16_t start = 0;
  std::memcpy(&start, view.data(), sizeof(start));

  // Leave the remaining bytes in a sliced view:
  std::span<std::byte> remaining = view.subspan(2);

  // Give "g++" a hard upper-bound proof to silence "-Walloc-size-larger-than=":
  if (remaining.size() > 0xffff) {
    fail(std::string("Maximum program size exceeded"));
  }

  // Allocate uninitialised array of the exact slice size:
  auto data = std::make_unique_for_overwrite<std::byte[]>(remaining.size());

  // Type-safe C++20 ranges copy (compiles down to memcpy):
  std::ranges::copy(remaining, data.get());

  return std::make_tuple(std::unique_ptr<std::byte[]>(std::move(data)), start);
}

program_labels parse_label_log(const std::string& label_log) {
  program_labels labels;
  std::ifstream ifs = open_file(label_log);
  std::string line;

  while (std::getline(ifs, line)) {
    std::string_view sv = trim(line);

    // Strip inline comments:
    const auto comment_pos = sv.find(';');
    if (comment_pos != std::string_view::npos) {
      sv = sv.substr(0, comment_pos);
    }

    // Skip empty lines:
    sv = trim(sv);
    if (sv.empty()) {
      continue;
    }

    // Split around "=":
    const auto eq_pos = sv.find('=');
    if (eq_pos == std::string_view::npos) {
      continue;
    }

    std::string_view name = trim(sv.substr(0, eq_pos));
    std::string_view val_str = trim(sv.substr(eq_pos + 1));

    // Strip the "$" hex prefix:
    if (val_str.starts_with('$')) {
      val_str.remove_prefix(1);
    } else {
      continue;
    }

    // Fast, non-allocating hex conversion:
    uint16_t address = 0;
    auto [ptr, ec] = std::from_chars(val_str.data(), val_str.data() + val_str.size(), address, 16);

    // Ensure the entire substring was valid hex and fit in uint16_t:
    if (ec == std::errc {} && ptr == val_str.data() + val_str.size()) {
      labels.emplace(std::string(name), address);
    }
  }

  return labels;
}

void report_watchpoint(std::tuple<uint64_t, std::reference_wrapper<const WatchPoint>> watchpoint) {
  const auto& [breakpoint_index, breakpoint] = watchpoint;
  CPURegs& Regs = GetRegs();
  std::optional<uint16_t> address = breakpoint.get().report_watchpoint_address(Regs);
  if (!address.has_value()) {
    return;
  }
  std::string label("");
  if (breakpoint.get().label()) {
    label = std::format(" in {:s}()", breakpoint.get().label().value());
  }
  std::cerr << std::format("Breakpoint {:d}.1, ${:04X}{:s}\n",
      breakpoint_index + 1, address.value(), label);
}

}  // anonymous namespace

cbmsim::cbmsim(const std::string& program_file, const std::string& label_log)
  : program_(read_program(program_file, label_log)) {}

void cbmsim::init() {
  MemInit();

  // Load program into memory:
  std::span<const unsigned char> view{
    program_.data(),
    program_.data_size(),
  };
  for (auto [index, byte_val] : view | std::views::enumerate) {
    MemWriteByte(program_.start() + index, byte_val);
  }

  Reset();
  SetCycles(0);
}

void cbmsim::execute(std::ostringstream *log) {
  while (1) {
    // Check if a watchpoint has been set at the current address:
    WatchPointList::WatchPointResult current_watchpoint = program_.has_watchpoint();
    if (current_watchpoint.has_value()) {
      report_watchpoint(current_watchpoint.value());
      break;
    }

    InsnStatus status = step(log);
    if (GetCycles() >= program_.max_cycles()) {
      std::cerr << "Maximum number of cycles reached\n";
      break;
    }
    if (status == InsnStatus::Exit) {
      break;
    }
  }
}

cbmprog& cbmsim::program() {
  return program_;
}

void cbmsim::run(uint64_t max_cycles, std::ostringstream *log) {
  program_.set_max_cycles(max_cycles);

  IterableStack<stack_frame> call_stack = program_.call_stack();
  stack_frame initial_frame = call_stack.top();

  CPURegs& Regs = GetRegs();

  Regs.PC = initial_frame.function_address;

  execute(log);
}

InsnStatus cbmsim::step(std::ostringstream *log) {
  auto [cycles, status] = ExecuteInsn(
      before_execute(program_, log),
      after_execute(program_, log));
  (void)cycles;
  return status;
}

cbmprog cbmsim::read_program(const std::string& program_file, const std::string& label_log) {
  auto [program_data, program_size] = read_file(program_file);
  auto [data, start] = extract_program_data(program_data.get(), program_size);

  auto labels = parse_label_log(label_log);

  cbmprog program = cbmprog(program_file, std::move(data), program_size - 2, std::move(labels), start);

  return program;
}

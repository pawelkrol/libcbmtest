// Copyright © 2026 Paweł Król

#pragma once

#include <cstddef>
#include <cstdint>

#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "cbmtest/cbmtypes.h"
#include "cbmtest/watchpoint.h"

constexpr uint64_t unlimited_cycles = std::numeric_limits<uint64_t>::max();

class cbmprog {
 public:
  cbmprog(
      const std::string program_file,
      std::unique_ptr<std::byte[]> data,
      std::size_t data_size,
      program_labels labels,
      uint16_t start);

  const std::string& file_name();
  const unsigned char *data();
  std::size_t data_size();
  program_labels& labels();
  uint16_t start();
  IterableStack<stack_frame>& call_stack();
  WatchPointList& watchpoints();
  uint64_t max_cycles();

  std::optional<program_labels::iterator> has_label(const char *label);
  std::optional<std::string_view> has_label(uint16_t address);
  WatchPointList::WatchPointResult has_watchpoint();
  void init_call_stack();
  void set_max_cycles(uint64_t max_cycles);

 private:
  const std::string file_name_;
  std::unique_ptr<std::byte[]> data_;
  std::size_t data_size_;
  program_labels labels_;
  uint16_t start_;
  IterableStack<stack_frame> call_stack_;
  WatchPointList watchpoints_;
  uint64_t max_cycles_;
};

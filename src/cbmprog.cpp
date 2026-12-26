// Copyright © 2026 Paweł Król

#include "cbmtest/cbmprog.h"

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "cbmtest/cbmtypes.h"
#include "cbmtest/watchpoint.h"

cbmprog::cbmprog(
    const std::string program_file,
    std::unique_ptr<std::byte[]> data,
    std::size_t data_size,
    program_labels labels,
    uint16_t start)
  : file_name_(program_file),
    data_(std::move(data)),
    data_size_(data_size),
    labels_(std::move(labels)),
    start_(start),
    // call_stack_(IterableStack<stack_frame>()),
    // watchpoints_(std::move(WatchPointList())),
    max_cycles_(unlimited_cycles) {}

const std::string& cbmprog::file_name() {
  return file_name_;
}

const unsigned char *cbmprog::data() {
  return reinterpret_cast<const unsigned char *>(data_.get());
}

std::size_t cbmprog::data_size() {
  return data_size_;
}

program_labels& cbmprog::labels() {
  return labels_;
}

uint16_t cbmprog::start() {
  return start_;
}

IterableStack<stack_frame>& cbmprog::call_stack() {
  return call_stack_;
}

WatchPointList& cbmprog::watchpoints() {
  return watchpoints_;
}

uint64_t cbmprog::max_cycles() {
  return max_cycles_;
}

std::optional<program_labels::iterator> cbmprog::has_label(const char *label) {
  program_labels::iterator function = labels().find(label);

  if (function == labels().end()) {
    return std::nullopt;
  }

  return function;
}

std::optional<std::string_view> cbmprog::has_label(uint16_t address) {
  auto it = std::find_if(labels().begin(), labels().end(),
    [address](const auto& label) {
        return label.second == address;
    });

  if (it != labels().end()) {
    return it->first;
  } else {
    return std::nullopt;
  }
}

WatchPointList::WatchPointResult cbmprog::has_watchpoint() {
  return watchpoints().has_watchpoint(call_stack());
}

void cbmprog::init_call_stack() {
  call_stack_ = IterableStack<stack_frame>();
}

void cbmprog::set_max_cycles(uint64_t max_cycles) {
  max_cycles_ = max_cycles;
}

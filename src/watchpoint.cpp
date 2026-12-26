// Copyright © 2026 Paweł Król

#include "cbmtest/watchpoint.h"

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "cbmtest/6502.h"
#include "cbmtest/cbmtypes.h"

std::optional<uint16_t> WatchPoint::address() const noexcept {
  return std::nullopt;
}

const std::optional<std::string>& WatchPoint::label() const noexcept {
  return default_label_;
}

bool WatchPoint::match_watchpoint(uint16_t address) const noexcept {
  (void)address;
  return false;
}

bool WatchPoint::match_watchpoint(std::string_view label) const noexcept {
  (void)label;
  return false;
}

CodeWatchPoint::CodeWatchPoint(uint16_t address, std::optional<std::string_view> label)
  : address_(address), label_(label ? std::optional<std::string>(label.value()) : std::nullopt) {}

std::optional<uint16_t> CodeWatchPoint::address() const noexcept {
  return address_;
}

const std::optional<std::string>& CodeWatchPoint::label() const noexcept {
  return label_;
}

bool CodeWatchPoint::match_watchpoint(uint16_t address) const noexcept {
  return address_ == address;
}

bool CodeWatchPoint::match_watchpoint(std::string_view label) const noexcept {
  return label_ && *label_ == label;
}

bool CodeWatchPoint::match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept {
  (void)call_stack;
  return address_ == Regs.PC;
}

std::optional<uint16_t> CodeWatchPoint::report_watchpoint_address(CPURegs& Regs) const {
  (void)Regs;
  return address().value();
}

CustomWatchPoint::CustomWatchPoint(const CustomBreakpoint& callback)
  : callback_(callback) {
}

std::optional<uint16_t> CustomWatchPoint::address() const noexcept {
  return default_address_;
}

const std::optional<std::string>& CustomWatchPoint::label() const noexcept {
  return default_label_;
}

bool CustomWatchPoint::match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept {
  (void)call_stack;
  return callback_(Regs);
}

std::optional<uint16_t> CustomWatchPoint::report_watchpoint_address(CPURegs& Regs) const {
  return Regs.PC;
}

FinishWatchPoint::FinishWatchPoint(std::size_t stack_depth)
  : stack_depth_(stack_depth) {
}

std::optional<uint16_t> FinishWatchPoint::address() const noexcept {
  return default_address_;
}

const std::optional<std::string>& FinishWatchPoint::label() const noexcept {
  return default_label_;
}

std::size_t FinishWatchPoint::stack_depth() const noexcept {
  return stack_depth_;
}

bool FinishWatchPoint::match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept {
  (void)Regs;
  return call_stack.size() <= stack_depth_;
}

std::optional<uint16_t> FinishWatchPoint::report_watchpoint_address(CPURegs& Regs) const {
  (void)Regs;
  return std::nullopt;
}

StackWatchPoint::StackWatchPoint(uint8_t stack_pointer)
  : stack_pointer_(stack_pointer) {}

std::optional<uint16_t> StackWatchPoint::address() const noexcept {
  return default_address_;
}

const std::optional<std::string>& StackWatchPoint::label() const noexcept {
  return default_label_;
}

unsigned StackWatchPoint::stack_pointer() const noexcept {
  return stack_pointer_;
}

bool StackWatchPoint::match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept {
  (void)call_stack;
  return stack_pointer_ <= Regs.SP;
}

std::optional<uint16_t> StackWatchPoint::report_watchpoint_address(CPURegs& Regs) const {
  (void)Regs;
  return std::nullopt;
}

std::optional<uint64_t> WatchPointList::clear_finish_watchpoint() {
  // Search for the finish watchpoint:
  WatchPointList::WatchPointIterator it = std::ranges::find_if(watchpoints_, [](const auto& wp) {
    return wp && dynamic_cast<const FinishWatchPoint *>(wp.get());
  });

  // Check if a finish watchpoint was found:
  return clear_watchpoint(it);
}

std::optional<uint64_t> WatchPointList::clear_stack_watchpoint() {
  // Search for the stack watchpoint:
  WatchPointList::WatchPointIterator it = std::ranges::find_if(watchpoints_, [](const auto& wp) {
    return wp && dynamic_cast<const StackWatchPoint *>(wp.get());
  });

  // Check if a stack watchpoint was found:
  return clear_watchpoint(it);
}

std::optional<uint64_t> WatchPointList::clear_watchpoint(std::string_view label) {
  // Search for the matching label:
  WatchPointList::WatchPointIterator it = std::ranges::find_if(watchpoints_, [label](const auto& wp) {
    return wp && wp->match_watchpoint(label);
  });

  // Check if a label was found:
  return clear_watchpoint(it);
}

std::optional<uint64_t> WatchPointList::clear_watchpoint(uint16_t address) {
  // Search for the matching address:
  WatchPointList::WatchPointIterator it = std::ranges::find_if(watchpoints_, [address](const auto& wp) {
    return wp && wp->match_watchpoint(address);
  });

  // Check if an address was found:
  return clear_watchpoint(it);
}

WatchPointList::WatchPointResult WatchPointList::has_watchpoint(IterableStack<stack_frame>& call_stack) {
  CPURegs& Regs = GetRegs();

  // Search for the matching address:
  WatchPointList::WatchPointIterator it = std::ranges::find_if(watchpoints_, [&Regs, &call_stack](const auto& wp) {
    return wp && wp->match_watchpoint(Regs, call_stack);
  });

  // Check if an address was found:
  if (it != watchpoints_.end()) {
    return std::make_tuple(watchpoint_index(it), std::cref(*it->get()));
  } else {
    return std::nullopt;
  }
}

void WatchPointList::set_custom_watchpoint(const CustomBreakpoint& callback) {
  watchpoints_.push_back(std::make_unique<CustomWatchPoint>(callback));
}

void WatchPointList::set_finish_watchpoint(std::size_t stack_depth) {
  watchpoints_.push_back(std::make_unique<FinishWatchPoint>(stack_depth));
}

void WatchPointList::set_stack_watchpoint(uint16_t stack_pointer) {
  watchpoints_.push_back(std::make_unique<StackWatchPoint>(stack_pointer));
}

void WatchPointList::set_watchpoint(uint16_t address, std::optional<std::string_view> label) {
  std::optional<std::string> _label = label.has_value() ? std::optional<std::string>(label.value()) : std::nullopt;
  watchpoints_.push_back(std::make_unique<CodeWatchPoint>(address, label));
}

void WatchPointList::set_watchpoint(program_labels::iterator function) {
  std::string function_name = function->first;
  uint16_t function_address = function->second;

  watchpoints_.push_back(std::make_unique<CodeWatchPoint>(function_address, function_name));
}

WatchPointList::WatchPointIterator WatchPointList::begin() const noexcept {
  return watchpoints_.begin();
}

WatchPointList::WatchPointIterator WatchPointList::end() const noexcept {
  return watchpoints_.end();
}

std::size_t WatchPointList::size() const noexcept {
  return watchpoints_.size();
}

std::optional<uint64_t> WatchPointList::clear_watchpoint(WatchPointList::WatchPointIterator& it) {
  if (it != watchpoints_.end()) {
    uint64_t index = watchpoint_index(it);
    watchpoints_[index] = nullptr;
    if (dynamic_cast<const FinishWatchPoint *>(it->get())) {
      return std::nullopt;
    } else if (dynamic_cast<const StackWatchPoint *>(it->get())) {
      return std::nullopt;
    } else {
      return index;
    }
  } else {
    return std::nullopt;
  }
}

uint64_t WatchPointList::watchpoint_index(WatchPointList::WatchPointIterator& it) const {
  return std::distance(watchpoints_.begin(), it);
}

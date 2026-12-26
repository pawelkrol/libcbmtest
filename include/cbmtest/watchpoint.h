// Copyright © 2026 Paweł Król

#pragma once

#include <cstddef>
#include <cstdint>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "cbmtest/6502.h"
#include "cbmtest/cbmtypes.h"

using CustomBreakpoint = std::function<bool(CPURegs& Regs)>;

class WatchPoint {
 public:
  virtual ~WatchPoint() = default;

  virtual std::optional<uint16_t> address() const noexcept;
  virtual const std::optional<std::string>& label() const noexcept;

  virtual bool match_watchpoint(uint16_t address) const noexcept;
  virtual bool match_watchpoint(std::string_view label) const noexcept;
  virtual bool match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept = 0;

  virtual std::optional<uint16_t> report_watchpoint_address(CPURegs& Regs) const = 0;

 protected:
  static constexpr std::optional<uint16_t> default_address_ = std::nullopt;
  static constexpr std::optional<std::string> default_label_ = std::nullopt;
};

class CodeWatchPoint : virtual public WatchPoint {
 public:
  explicit CodeWatchPoint(uint16_t address, std::optional<std::string_view> label = std::nullopt);

  std::optional<uint16_t> address() const noexcept override;
  const std::optional<std::string>& label() const noexcept override;

  bool match_watchpoint(uint16_t address) const noexcept override;
  bool match_watchpoint(std::string_view label) const noexcept override;
  bool match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept override;

  std::optional<uint16_t> report_watchpoint_address(CPURegs& Regs) const override;

 protected:
  uint16_t address_;
  std::optional<std::string> label_;
};

class CustomWatchPoint : virtual public WatchPoint {
 public:
  explicit CustomWatchPoint(const CustomBreakpoint& callback);

  std::optional<uint16_t> address() const noexcept override;
  const std::optional<std::string>& label() const noexcept override;

  bool match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept override;

  std::optional<uint16_t> report_watchpoint_address(CPURegs& Regs) const override;

 protected:
  const CustomBreakpoint& callback_;
};

class FinishWatchPoint : virtual public WatchPoint {
 public:
  explicit FinishWatchPoint(std::size_t stack_depth);

  std::optional<uint16_t> address() const noexcept override;
  const std::optional<std::string>& label() const noexcept override;
  std::size_t stack_depth() const noexcept;

  bool match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept override;

  std::optional<uint16_t> report_watchpoint_address(CPURegs& Regs) const override;

 protected:
  std::size_t stack_depth_;
};

class StackWatchPoint : virtual public WatchPoint {
 public:
  explicit StackWatchPoint(uint8_t stack_pointer);

  std::optional<uint16_t> address() const noexcept override;
  const std::optional<std::string>& label() const noexcept override;
  unsigned stack_pointer() const noexcept;

  bool match_watchpoint(CPURegs& Regs, IterableStack<stack_frame>& call_stack) const noexcept override;

  std::optional<uint16_t> report_watchpoint_address(CPURegs& Regs) const override;

 protected:
  uint8_t stack_pointer_;
};

class WatchPointList {
 public:
  // WatchPointList is move-only:
  WatchPointList() = default;
  WatchPointList(const WatchPointList&) = delete;
  WatchPointList& operator=(const WatchPointList&) = delete;
  WatchPointList(WatchPointList&&) = default;
  WatchPointList& operator=(WatchPointList&&) = default;

  using WatchPointContainer = std::vector<std::unique_ptr<WatchPoint>>;
  using WatchPointIterator = WatchPointContainer::const_iterator;
  using WatchPointResult = const std::optional<std::tuple<uint64_t, std::reference_wrapper<const WatchPoint>>>;

  std::optional<uint64_t> clear_finish_watchpoint();
  std::optional<uint64_t> clear_stack_watchpoint();
  std::optional<uint64_t> clear_watchpoint(std::string_view label);
  std::optional<uint64_t> clear_watchpoint(uint16_t address);

  WatchPointResult has_watchpoint(IterableStack<stack_frame>& call_stack);

  void set_custom_watchpoint(const CustomBreakpoint& callback);
  void set_finish_watchpoint(std::size_t stack_depth);
  void set_stack_watchpoint(uint16_t stack_pointer);
  void set_watchpoint(uint16_t address, std::optional<std::string_view> label);
  void set_watchpoint(program_labels::iterator function);

  WatchPointIterator begin() const noexcept;
  WatchPointIterator end() const noexcept;
  std::size_t size() const noexcept;

 private:
  WatchPointContainer watchpoints_;

  std::optional<uint64_t> clear_watchpoint(WatchPointIterator& it);

  uint64_t watchpoint_index(WatchPointIterator& it) const;
};

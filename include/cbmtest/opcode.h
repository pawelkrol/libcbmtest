// Copyright © 2026 Paweł Król

#pragma once

#include <cstdint>

#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cbmtest/cbmtypes.h"

class OpCode {
 public:
  OpCode() = default;

  void init();

  virtual uint8_t cycles() const = 0;

  virtual uint8_t memSize() const = 0;

  std::vector<unsigned char> bytes();
  uint16_t pc();

  virtual std::string symName() const = 0;

  virtual ~OpCode() = default;

  // Declare the overload as a friend so it can access private members:
  friend std::ostream& operator<<(std::ostream& os, const OpCode& sym);

  std::vector<unsigned char> argBytes();

  uint8_t argByte();
  uint16_t argWord();

  virtual std::optional<std::string_view> argLabel(program_labels& labels);

  std::string formattedArgValue();
  std::string formattedArgValue(std::string_view value);

 protected:
  virtual std::string argFormat() = 0;

  virtual std::string argValue() = 0;

  std::vector<unsigned char> bytes_;
  uint16_t pc_ = 0x0000;

 private:
  std::vector<unsigned char> get_bytes();
  uint16_t get_pc();

  void init_bytes();
  void init_pc();
};

class OpCode_SP : virtual public OpCode {
 public:
  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodePop_SP : virtual public OpCode_SP {
 public:
  uint8_t cycles() const override;
};

class OpCodePush_SP : virtual public OpCode_SP {
 public:
  uint8_t cycles() const override;
};

class OpCode_IMP : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeReturn_IMP : virtual public OpCode_IMP {
 public:
  uint8_t cycles() const override;
};

class OpCode_IMM : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_ZP : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_ZPX : virtual public OpCode_ZP {
 public:
  uint8_t cycles() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_ZPY : virtual public OpCode_ZP {
 public:
  uint8_t cycles() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_ABS : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

  std::optional<std::string_view> argLabel(program_labels& labels) override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeCall_ABS : virtual public OpCode_ABS {
 public:
  uint8_t cycles() const override;
};

class OpCodeJump_ABS : virtual public OpCode_ABS {
 public:
  uint8_t cycles() const override;
};

class OpCode_IND : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;
};

class OpCodeJump_IND : virtual public OpCode_IND {
 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_ABSX : virtual public OpCode_ABS {
 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeStore_ABSX : virtual public OpCode_ABSX {
 public:
  uint8_t cycles() const override;
};

class OpCode_ABSY : virtual public OpCode_ABS {
 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeStore_ABSY : virtual public OpCode_ABSX {
 public:
  uint8_t cycles() const override;
};

class OpCode_INDX : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_INDY : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeStore_INDY : virtual public OpCode_INDY {
 public:
  uint8_t cycles() const override;
};

class OpCode_REL : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCode_AC : virtual public OpCode {
 public:
  uint8_t cycles() const override;

  uint8_t memSize() const override;

 protected:
  std::string argFormat() override;

  std::string argValue() override;
};

class OpCodeModify_ZP : virtual public OpCode_ZP {
 public:
  uint8_t cycles() const override;
};

class OpCodeModify_ABS : virtual public OpCode_ABS {
 public:
  uint8_t cycles() const override;
};

class OpCodeModify_ZPX : virtual public OpCode_ZPX {
 public:
  uint8_t cycles() const override;
};

class OpCodeModify_ABSX : virtual public OpCode_ABSX {
 public:
  uint8_t cycles() const override;
};

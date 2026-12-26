// Copyright © 2026 Paweł Król

#include "cbmtest/opcode.h"

#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <format>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "cbmtest/6502.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/memory.h"

void OpCode::init() {
  init_pc();
  init_bytes();
}

std::vector<unsigned char> OpCode::bytes() {
  if (bytes_.empty()) {
    init_bytes();
  }
  return bytes_;
}

uint16_t OpCode::pc() {
  if (pc_ == 0x0000) {
    init_pc();
  }
  return pc_;
}

std::ostream& operator<<(std::ostream& os, const OpCode& opcode) {
  os << opcode.symName();
  // Returning "os" allows chaining like: "std::cout << opc1 << opc2;"
  return os;
}

std::vector<unsigned char> OpCode::argBytes() {
  std::vector<unsigned char> _bytes = bytes();
  return std::vector<unsigned char>(std::next(_bytes.begin()), _bytes.end());
}

uint8_t OpCode::argByte() {
  return argBytes().front();
}

uint16_t OpCode::argWord() {
  return std::bit_cast<uint16_t>(std::array<unsigned char, 2>{argBytes()[0], argBytes()[1]});
}

std::optional<std::string_view> OpCode::argLabel(program_labels& labels) {
  (void)labels;
  return std::nullopt;
}

std::string OpCode::formattedArgValue() {
  return formattedArgValue(argValue());
}

std::string OpCode::formattedArgValue(std::string_view value) {
  return std::vformat(argFormat(), std::make_format_args(value));
}

std::vector<unsigned char> OpCode::get_bytes() {
  return MemReadBytes(pc(), memSize());
}

uint16_t OpCode::get_pc() {
  CPURegs& Regs = GetRegs();
  return Regs.PC;
}

void OpCode::init_bytes() {
  bytes_ = get_bytes();
}

void OpCode::init_pc() {
  pc_ = get_pc();
}

uint8_t OpCode_SP::memSize() const {
  return 0x01;
}

std::string OpCode_SP::argFormat() {
  return "{:s}";
}

std::string OpCode_SP::argValue() {
  return "";
}

uint8_t OpCodePop_SP::cycles() const {
  return 0x04;
}

uint8_t OpCodePush_SP::cycles() const {
  return 0x03;
}

uint8_t OpCode_IMP::cycles() const {
  return 0x02;
}

uint8_t OpCode_IMP::memSize() const {
  return 0x01;
}

std::string OpCode_IMP::argFormat() {
  return "{:s}";
}

std::string OpCode_IMP::argValue() {
  return "";
}

uint8_t OpCodeReturn_IMP::cycles() const {
  return 0x06;
}

uint8_t OpCode_IMM::cycles() const {
  return 0x02;
}

uint8_t OpCode_IMM::memSize() const {
  return 0x02;
}

std::string OpCode_IMM::argFormat() {
  return "#{:s}";
}

std::string OpCode_IMM::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCode_ZP::cycles() const {
  return 0x03;
}

uint8_t OpCode_ZP::memSize() const {
  return 0x02;
}

std::string OpCode_ZP::argFormat() {
  return "{:s}";
}

std::string OpCode_ZP::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCode_ZPX::cycles() const {
  return 0x04;
}

std::string OpCode_ZPX::argFormat() {
  return "{:s},X";
}

std::string OpCode_ZPX::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCode_ZPY::cycles() const {
  return 0x04;
}

std::string OpCode_ZPY::argFormat() {
  return "{:s},Y";
}

std::string OpCode_ZPY::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCode_ABS::cycles() const {
  return 0x04;
}

uint8_t OpCode_ABS::memSize() const {
  return 0x03;
}

std::optional<std::string_view> OpCode_ABS::argLabel(program_labels& labels) {
  auto it = std::find_if(labels.begin(), labels.end(), [this](const auto& label) {
    return label.second == this->argWord();
  });
  if (it != labels.end()) {
    return it->first;
  } else {
    return std::nullopt;
  }
}

std::string OpCode_ABS::argFormat() {
  return "{:s}";
}

std::string OpCode_ABS::argValue() {
  return std::format("${:04X}", argWord());
}

uint8_t OpCodeCall_ABS::cycles() const {
  return 0x06;
}

uint8_t OpCodeJump_ABS::cycles() const {
  return 0x03;
}

uint8_t OpCode_IND::cycles() const {
  return 0x05;
}

uint8_t OpCode_IND::memSize() const {
  return 0x03;
}

std::string OpCodeJump_IND::argFormat() {
  return "({:s})";
}

std::string OpCodeJump_IND::argValue() {
  return std::format("${:04X}", argWord());
}

std::string OpCode_ABSX::argFormat() {
  return "{:s},X";
}

std::string OpCode_ABSX::argValue() {
  return std::format("${:04X}", argWord());
}

uint8_t OpCodeStore_ABSX::cycles() const {
  return 0x05;
}

std::string OpCode_ABSY::argFormat() {
  return "{:s},Y";
}

std::string OpCode_ABSY::argValue() {
  return std::format("${:04X}", argWord());
}

uint8_t OpCodeStore_ABSY::cycles() const {
  return 0x05;
}

uint8_t OpCode_INDX::cycles() const {
  return 0x06;
}

uint8_t OpCode_INDX::memSize() const {
  return 0x02;
}

std::string OpCode_INDX::argFormat() {
  return "({:s},X)";
}

std::string OpCode_INDX::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCode_INDY::cycles() const {
  return 0x05;
}

uint8_t OpCode_INDY::memSize() const {
  return 0x02;
}

std::string OpCode_INDY::argFormat() {
  return "({:s}),Y";
}

std::string OpCode_INDY::argValue() {
  return std::format("${:02X}", argByte());
}

uint8_t OpCodeStore_INDY::cycles() const {
  return 0x06;
}

uint8_t OpCode_REL::cycles() const {
  return 0x02;
}

uint8_t OpCode_REL::memSize() const {
  return 0x02;
}

std::string OpCode_REL::argFormat() {
  return "{:s}";
}

std::string OpCode_REL::argValue() {
  CPURegs& Regs = GetRegs();
  return std::format("${:04X}", (Regs.PC + argByte() + memSize()) & 0xffff);
}

uint8_t OpCode_AC::cycles() const {
  return 0x02;
}

uint8_t OpCode_AC::memSize() const {
  return 0x01;
}

std::string OpCode_AC::argFormat() {
  return "{}";
}

std::string OpCode_AC::argValue() {
  return "A";
}

uint8_t OpCodeModify_ZP::cycles() const {
  return 0x05;
}

uint8_t OpCodeModify_ABS::cycles() const {
  return 0x06;
}

uint8_t OpCodeModify_ZPX::cycles() const {
  return 0x06;
}

uint8_t OpCodeModify_ABSX::cycles() const {
  return 0x07;
}

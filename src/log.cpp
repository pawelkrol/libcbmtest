// Copyright © 2026 Paweł Król

#include "cbmtest/log.h"

#include <cstddef>

#include <format>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/path.hpp>

#include "cbmtest/6502.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/fileutils.h"
#include "cbmtest/flags.h"
#include "cbmtest/memory.h"
#include "cbmtest/opcode.h"

namespace fs = boost::filesystem;

void log_instruction(OpCode& opcode, std::ostringstream *log, program_labels& labels) {
  CPURegs& Regs = GetRegs();

  std::string bytes = opcode.bytes()
      | std::views::transform([](unsigned char byte) { return std::format("{:02X}", byte); })
      | std::views::join_with(' ')
      | std::ranges::to<std::string>();

  // Append the instruction with a code label instead of a numeric value (if it is known):
  std::string instructionLabelled("");
  std::optional<std::string_view> label = opcode.argLabel(labels);
  if (label.has_value()) {
    // Convert label text to argument value, e.g. "JSR $10EA" --> "JSR set_zero":
    instructionLabelled = std::format(" ; {:s} {:s}",
      opcode.symName(),
      opcode.formattedArgValue(label.value()));
  }

  std::string instruction = std::format(
      ".C:{:04X} {:<11s} {:s} {:<10s} - A:{:02X} X:{:02X} Y:{:02X} SP:{:02X} {:s} {:010d}{:s}\n",
      Regs.PC & 0xffff,
      bytes,
      opcode.symName(),
      opcode.formattedArgValue(),
      Regs.AC & 0xff,
      Regs.XR & 0xff,
      Regs.YR & 0xff,
      Regs.SP & 0xff,
      statusFlags(Regs.SR),
      GetCycles(),
      instructionLabelled);

  *log << instruction;
}

void log_registers(std::ostringstream *log) {
  CPURegs& Regs = GetRegs();

  std::string registers = std::format(
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n.;{:04x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:s}\n",
      Regs.PC & 0xffff,
      Regs.AC & 0xff,
      Regs.XR & 0xff,
      Regs.YR & 0xff,
      Regs.SP & 0xff,
      MemReadByte(0x0000) & 0xff,
      MemReadByte(0x0001) & 0xff,
      statusFlags(Regs.SR));

  *log << registers;
}

void write_log(const char *file, std::ostringstream& log) {
  std::string str = log.str();
  std::byte *bytes = reinterpret_cast<std::byte *>(const_cast<char *>(str.c_str()));
  write_file(fs::path(file), bytes, str.size());
}

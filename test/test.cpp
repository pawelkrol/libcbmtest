// Copyright © 2026 Paweł Król

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <cstddef>
#include <cstdint>

#include <array>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <boost/filesystem.hpp>

#include "doctest/doctest.h"

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"
#include "cbmtest/cbmsim.h"
#include "cbmtest/cbmtest.h"
#include "cbmtest/cbmtypes.h"
#include "cbmtest/fileutils.h"
#include "cbmtest/log.h"
#include "cbmtest/memory.h"
#include "cbmtest/watchpoint.h"

namespace fs = boost::filesystem;

namespace {

const fs::path fixtures = fs::path("fixtures");

const fs::path _program_file = fixtures / "number-to-petscii.prg";
const fs::path _label_log = fixtures / "number-to-petscii.log";

struct TestCaseFixture {
  const std::string program_file = fs::canonical(_program_file).string();
  const std::string label_log = fs::canonical(_label_log).string();
};

const std::array<uint8_t, 64> program_head_data{
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48,
  0x29, 0xf0, 0x4a, 0x4a, 0x4a, 0x4a, 0x8d, 0x01,
  0x10, 0x68, 0x29, 0x0f, 0x8d, 0x02, 0x10, 0xa9,
  0x00, 0x8d, 0x03, 0x10, 0xa2, 0x02, 0x60, 0x48,
  0x8a, 0x48, 0x29, 0xf0, 0x4a, 0x4a, 0x4a, 0x4a,
  0x8d, 0x01, 0x10, 0x68, 0x29, 0x0f, 0x8d, 0x02,
  0x10, 0x68, 0x48, 0x29, 0xf0, 0x4a, 0x4a, 0x4a,
  0x4a, 0x8d, 0x03, 0x10, 0x68, 0x29, 0x0f, 0x8d,
};

}  // anonymous namespace

TEST_CASE_FIXTURE(TestCaseFixture, "read program") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  std::unordered_map<std::string, uint16_t> labels = program.labels();
  CHECK_EQ(labels.at("byte_to_hex"), 0x1007);
  CHECK_EQ(labels.at("word_to_hex"), 0x101f);
  CHECK_EQ(labels.at("signed_byte_to_dec"), 0x104a);
  CHECK_EQ(labels.at("signed_word_to_dec"), 0x105c);
  CHECK_EQ(labels.at("unsigned_byte_to_dec"), 0x107c);
  CHECK_EQ(labels.at("unsigned_byte_to_dec"), 0x107c);
  CHECK_EQ(labels.at("set_zero"), 0x10ea);
  CHECK_EQ(labels.at("add_one"), 0x10f6);
  CHECK_EQ(labels.at("shift_left"), 0x113a);
  CHECK_EQ(labels.at("number_to_petscii"), 0x115f);

  const unsigned char *data = program.data();
  std::size_t data_size = program.data_size();
  for (int64_t i = 0; i < 64; ++i) {
    CHECK_EQ(*(data + i), program_head_data.at(i));
  }
  CHECK_EQ(data_size, 396);

  uint16_t start = program.start();
  CHECK_EQ(start, 0x1000);
}

TEST_CASE_FIXTURE(TestCaseFixture, "init simulator") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CHECK_EQ(MemReadByte(0x0100), 0xff);
  CHECK_EQ(MemReadWord(0xfffc), 0xfce2);

  for (int64_t i = 0; i < 64; ++i) {
    CHECK_EQ(MemReadByte(program.start() + i), program_head_data.at(i));
  }

  CPURegs& Regs = GetRegs();

  CHECK_EQ(Regs.SR, 0);
  CHECK_EQ(Regs.PC, 0xfce2);
}

TEST_CASE_FIXTURE(TestCaseFixture, "call 'byte_to_hex'") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert:
  Regs.AC = 0xd5;

  // Convert an 8-bit number to a sequence of digits:
  call(simulator, "byte_to_hex");

  // Plus sign:
  CHECK_EQ(MemReadByte(program.labels().at("sign")), 0x00);
  // Digits:
  auto digits = MemReadBytes(program.labels().at("number"), Regs.XR);
  std::vector<unsigned char> expected_digits = { 0x0d, 0x05 };
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(digits.at(i), expected_digits.at(i));
  }
  // Number of digits:
  CHECK_EQ(Regs.XR, 0x02);
}

TEST_CASE_FIXTURE(TestCaseFixture, "call 'number_to_petscii'") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Sign to convert:
  MemWriteByte(program.labels().at("sign"), 0x00);
  // Number of digits:
  Regs.XR = 0x04;
  // Digits to convert:
  std::vector<unsigned char> digits = { 0x00, 0x03, 0x0e, 0x08 };
  MemWriteBytes(program.labels().at("number"), digits);

  // Convert a number to a PETSCII string:
  call(simulator, "number_to_petscii");

  // Plus sign "+":
  CHECK_EQ(MemReadByte(program.labels().at("sign")), 0x2b);
  // PETSCII text "03e8":
  auto text = MemReadBytes(program.labels().at("number"), 0x04);
  std::vector<unsigned char> expected_text = { 0x30, 0x33, 0x45, 0x38 };
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(text.at(i), expected_text.at(i));
  }
}

TEST_CASE_FIXTURE(TestCaseFixture, "call 'word_to_hex'") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x40;
  // Number to convert (hi byte):
  Regs.XR = 0x3f;

  // Convert a 16-bit number to a sequence of digits:
  call(simulator, "word_to_hex");

  // Plus sign:
  CHECK_EQ(MemReadByte(program.labels().at("sign")), 0x00);
  // Digits:
  auto digits = MemReadBytes(program.labels().at("number"), Regs.XR);
  std::vector<unsigned char> expected_digits = { 0x03, 0x0f, 0x04, 0x00 };
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(digits.at(i), expected_digits.at(i));
  }
  // Number of digits:
  CHECK_EQ(Regs.XR, 0x04);
}

TEST_CASE_FIXTURE(TestCaseFixture, "call 'unsigned_word_to_dec'") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x40;
  // Number to convert (hi byte):
  Regs.XR = 0x3f;

  // Convert a 16-bit unsigned value to a decimal number:
  call(simulator, "unsigned_word_to_dec");

  // Digits:
  auto digits = MemReadBytes(program.labels().at("number"), Regs.XR);
  std::vector<unsigned char> expected_digits = { 0x01, 0x06, 0x01, 0x09, 0x02 }; // 16192
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(digits.at(i), expected_digits.at(i));
  }
  // Number of digits:
  CHECK_EQ(Regs.XR, 0x05);
}

TEST_CASE_FIXTURE(TestCaseFixture, "breakpoint by label") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, "add_one");
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");

  for (unsigned i = 0x08; i > 0x00; --i) {
    CHECK_EQ(Regs.YR, i);
    cont(simulator);
  }
  CHECK_EQ(Regs.YR, 0x00);
}

TEST_CASE_FIXTURE(TestCaseFixture, "breakpoint by labelled address") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, 0x10f6);
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");

  for (unsigned i = 0x08; i > 0x00; --i) {
    CHECK_EQ(Regs.YR, i);
    cont(simulator);
  }
  CHECK_EQ(Regs.YR, 0x00);
}

TEST_CASE_FIXTURE(TestCaseFixture, "breakpoint by address") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  bool success = breakpoint(simulator, 0x10ed);
  CHECK(success);

  call(simulator, "set_zero");
  CHECK_EQ(Regs.PC, 0x10ed);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(!label.has_value());

  for (unsigned i = 0x06; i > 0x00; --i) {
    CHECK_EQ(Regs.YR, 0x06 - i);
    cont(simulator);
  }
  CHECK_EQ(Regs.YR, 0x06);
}

TEST_CASE_FIXTURE(TestCaseFixture, "breakpoint by invalid label") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x40;
  // Number to convert (hi byte):
  Regs.XR = 0x3f;

  bool success = breakpoint(simulator, "add_two");
  CHECK(!success);

  call(simulator, "unsigned_word_to_dec");

  // Digits:
  auto digits = MemReadBytes(program.labels().at("number"), Regs.XR);
  std::vector<unsigned char> expected_digits = { 0x01, 0x06, 0x01, 0x09, 0x02 }; // 16192
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(digits.at(i), expected_digits.at(i));
  }
  // Number of digits:
  CHECK_EQ(Regs.XR, 0x05);
}

TEST_CASE_FIXTURE(TestCaseFixture, "step") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, "add_one");
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  step(simulator);
  CHECK_EQ(Regs.PC, 0x10f9);
  step(simulator);
  CHECK_EQ(Regs.PC, 0x10fb);
}

TEST_CASE_FIXTURE(TestCaseFixture, "step into function") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, 0x10cb);
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10cb);

  step(simulator);
  CHECK_EQ(Regs.PC, 0x10cc);
  step(simulator);
  CHECK_EQ(Regs.PC, 0x10ea);
}

TEST_CASE_FIXTURE(TestCaseFixture, "clear breakpoint by label") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, "add_one");
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");

  clear(simulator, "add_one");
  clear(simulator, "set_zero");
  clear(simulator, "clear_seven");

  cont(simulator);
  CHECK_NE(Regs.PC, 0x10f6);
}

TEST_CASE_FIXTURE(TestCaseFixture, "clear breakpoint by address") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, 0x10f6);
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");

  clear(simulator, 0x10f6);
  clear(simulator, 0x1418);

  cont(simulator);
  CHECK_NE(Regs.PC, 0x10f6);
}

TEST_CASE_FIXTURE(TestCaseFixture, "next") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  bool success = breakpoint(simulator, "set_zero");
  CHECK(success);

  call(simulator, "set_zero");
  CHECK_EQ(Regs.PC, 0x10ea);

  next(simulator);
  CHECK_EQ(Regs.PC, 0x10ec);
  next(simulator);
  CHECK_EQ(Regs.PC, 0x10ed);
  next(simulator);
  CHECK_EQ(Regs.PC, 0x10f0);
}

TEST_CASE_FIXTURE(TestCaseFixture, "step over function") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, 0x10cb);
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10cb);

  next(simulator);
  CHECK_EQ(Regs.PC, 0x10cc);
  next(simulator);
  CHECK_EQ(Regs.PC, 0x10cf);
  next(simulator);
  CHECK_EQ(Regs.PC, 0x10d0);
}

TEST_CASE_FIXTURE(TestCaseFixture, "finish") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, "add_one");
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);
  CHECK_EQ(Regs.YR, 0x08);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");

  finish(simulator);
  CHECK_EQ(Regs.PC, 0x10d8);
  CHECK_EQ(Regs.YR, 0x08);
}

TEST_CASE_FIXTURE(TestCaseFixture, "backtrace") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  bool success = breakpoint(simulator, "add_one");
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");

  CHECK_EQ(backtrace(simulator),
      "#0  $10F6 in add_one ()\n"
      "#1  $10D5 in unsigned_word_to_dec ()\n");

  next(simulator);

  CHECK_EQ(backtrace(simulator),
      "#0  $10F9 in add_one ()\n"
      "#1  $10D5 in unsigned_word_to_dec ()\n");

  finish(simulator);

  CHECK_EQ(backtrace(simulator),
      "#0  $10D8 in unsigned_word_to_dec ()\n");
}

TEST_CASE_FIXTURE(TestCaseFixture, "run 'byte_to_hex'") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert:
  Regs.AC = 0xd5;

  // Convert an 8-bit number to a sequence of digits:
  uint16_t start = program.has_label("byte_to_hex").value()->second;
  uint64_t max_cycles = 10;
  run(simulator, start, nullptr, max_cycles);

  CHECK_EQ(Regs.AC, 0x1a);
  CHECK_EQ(GetCycles(), 11);

  CHECK_EQ(backtrace(simulator),
      "#0  $100D in main ()\n");
}

TEST_CASE_FIXTURE(TestCaseFixture, "log") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert:
  Regs.AC = 0xd5;

  std::ostringstream oss;

  // Convert an 8-bit number to a sequence of digits:
  call(simulator, "byte_to_hex", &oss);

  CHECK_EQ(oss.str(),
      ".C:1007 48          PHA            - A:D5 X:01 Y:08 SP:FF ..-..... 0000000000\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1008 d5 01 08 fe ff ff ..-.....\n"
      ".C:1008 29 F0       AND #$F0       - A:D5 X:01 Y:08 SP:FE ..-..... 0000000003\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;100a d0 01 08 fe ff ff N.-.....\n"
      ".C:100A 4A          LSR A          - A:D0 X:01 Y:08 SP:FE N.-..... 0000000005\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;100b 68 01 08 fe ff ff ..-.....\n"
      ".C:100B 4A          LSR A          - A:68 X:01 Y:08 SP:FE ..-..... 0000000007\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;100c 34 01 08 fe ff ff ..-.....\n"
      ".C:100C 4A          LSR A          - A:34 X:01 Y:08 SP:FE ..-..... 0000000009\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;100d 1a 01 08 fe ff ff ..-.....\n"
      ".C:100D 4A          LSR A          - A:1A X:01 Y:08 SP:FE ..-..... 0000000011\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;100e 0d 01 08 fe ff ff ..-.....\n"
      ".C:100E 8D 01 10    STA $1001      - A:0D X:01 Y:08 SP:FE ..-..... 0000000013 ; STA number\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1011 0d 01 08 fe ff ff ..-.....\n"
      ".C:1011 68          PLA            - A:0D X:01 Y:08 SP:FE ..-..... 0000000017\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1012 d5 01 08 ff ff ff N.-.....\n"
      ".C:1012 29 0F       AND #$0F       - A:D5 X:01 Y:08 SP:FF N.-..... 0000000021\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1014 05 01 08 ff ff ff ..-.....\n"
      ".C:1014 8D 02 10    STA $1002      - A:05 X:01 Y:08 SP:FF ..-..... 0000000023\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1017 05 01 08 ff ff ff ..-.....\n"
      ".C:1017 A9 00       LDA #$00       - A:05 X:01 Y:08 SP:FF ..-..... 0000000027\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;1019 00 01 08 ff ff ff ..-...Z.\n"
      ".C:1019 8D 03 10    STA $1003      - A:00 X:01 Y:08 SP:FF ..-...Z. 0000000029\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;101c 00 01 08 ff ff ff ..-...Z.\n"
      ".C:101C A2 02       LDX #$02       - A:00 X:01 Y:08 SP:FF ..-...Z. 0000000033\n"
      "  ADDR AC XR YR SP 00 01 NV-BDIZC\n"
      ".;101e 00 02 08 ff ff ff ..-.....\n"
      ".C:101E 60          RTS            - A:00 X:02 Y:08 SP:FF ..-..... 0000000035\n");
}

TEST_CASE_FIXTURE(TestCaseFixture, "I/O register") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  MemWriteByte(0x0001, 0x37);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0x94);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x9b);
  CHECK_EQ(MemReadByte(0xe000), 0x85);

  MemWriteByte(0x0001, 0x36);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x9b);
  CHECK_EQ(MemReadByte(0xe000), 0x85);

  MemWriteByte(0x0001, 0x35);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x9b);
  CHECK_EQ(MemReadByte(0xe000), 0xff);

  MemWriteByte(0x0001, 0x34);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0xff);
  CHECK_EQ(MemReadByte(0xe000), 0xff);

  MemWriteByte(0x0001, 0x33);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0x94);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x66);
  CHECK_EQ(MemReadByte(0xe000), 0x85);

  MemWriteByte(0x0001, 0x32);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x66);
  CHECK_EQ(MemReadByte(0xe000), 0x85);

  MemWriteByte(0x0001, 0x31);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0x66);
  CHECK_EQ(MemReadByte(0xe000), 0xff);

  MemWriteByte(0x0001, 0x30);

  CHECK_EQ(MemReadByte(0x8000), 0xff);
  CHECK_EQ(MemReadByte(0xa000), 0xff);
  CHECK_EQ(MemReadByte(0xc000), 0xff);
  CHECK_EQ(MemReadByte(0xd011), 0xff);
  CHECK_EQ(MemReadByte(0xe000), 0xff);

  MemWriteByte(0x0001, 0x37);

  MemWriteByte(0x8000, 0x00);
  MemWriteByte(0xa000, 0x00);
  MemWriteByte(0xc000, 0x00);
  MemWriteByte(0xd011, 0x00);
  MemWriteByte(0xe000, 0x00);

  CHECK_EQ(MemReadByte(0x8000), 0x00);
  CHECK_EQ(MemReadByte(0xa000), 0x94);
  CHECK_EQ(MemReadByte(0xc000), 0x00);
  CHECK_EQ(MemReadByte(0xd011), 0x00);
  CHECK_EQ(MemReadByte(0xe000), 0x85);

  MemWriteByte(0x0001, 0x34);

  CHECK_EQ(MemReadByte(0x8000), 0x00);
  CHECK_EQ(MemReadByte(0xa000), 0x00);
  CHECK_EQ(MemReadByte(0xc000), 0x00);
  CHECK_EQ(MemReadByte(0xd011), 0xff);
  CHECK_EQ(MemReadByte(0xe000), 0x00);

  MemWriteByte(0x8000, 0x80);
  MemWriteByte(0xa000, 0x80);
  MemWriteByte(0xc000, 0x80);
  MemWriteByte(0xd011, 0x80);
  MemWriteByte(0xe000, 0x80);

  CHECK_EQ(MemReadByte(0x8000), 0x80);
  CHECK_EQ(MemReadByte(0xa000), 0x80);
  CHECK_EQ(MemReadByte(0xc000), 0x80);
  CHECK_EQ(MemReadByte(0xd011), 0x80);
  CHECK_EQ(MemReadByte(0xe000), 0x80);

  MemWriteByte(0x0001, 0x37);

  CHECK_EQ(MemReadByte(0x8000), 0x80);
  CHECK_EQ(MemReadByte(0xa000), 0x94);
  CHECK_EQ(MemReadByte(0xc000), 0x80);
  CHECK_EQ(MemReadByte(0xd011), 0x00);
  CHECK_EQ(MemReadByte(0xe000), 0x85);
}

TEST_CASE_FIXTURE(TestCaseFixture, "breakpoint by custom callback") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());
  cbmprog& program = simulator.program();

  simulator.init();

  CPURegs& Regs = GetRegs();

  // Number to convert (lo byte):
  Regs.AC = 0x08;
  // Number to convert (hi byte):
  Regs.XR = 0x01;

  CustomBreakpoint callback = [&program](CPURegs& Regs) -> bool {
    std::optional<std::string_view> label = program.has_label(Regs.PC);
    if (label.has_value() && label.value() == "add_one" && Regs.XR == 0x01 && Regs.YR == 0x04) {
      return true;
    } else {
      return false;
    }
  };

  bool success = breakpoint(simulator, callback);
  CHECK(success);

  call(simulator, "unsigned_word_to_dec");
  CHECK_EQ(Regs.PC, 0x10f6);

  std::optional<std::string_view> label = program.has_label(Regs.PC);
  CHECK(label.has_value());
  CHECK_EQ(label.value(), "add_one");
  CHECK_EQ(Regs.XR, 0x01);
  CHECK_EQ(Regs.YR, 0x04);

  cont(simulator);

  // Digits:
  auto digits = MemReadBytes(program.labels().at("number"), Regs.XR);
  std::vector<unsigned char> expected_digits = { 0x02, 0x06, 0x04 }; // 264
  for (int64_t i = 0; i < Regs.XR; ++i) {
    CHECK_EQ(digits.at(i), expected_digits.at(i));
  }
  // Number of digits:
  CHECK_EQ(Regs.XR, 0x03);
}

TEST_CASE_FIXTURE(TestCaseFixture, "stack overflow") {
  cbmsim simulator = cbmsim(program_file.c_str(), label_log.c_str());

  simulator.init();

  CHECK_THROWS_WITH_AS(call(simulator, "stack_overflow"), "Stack overflow error", std::overflow_error);
}

// Copyright © 2026 Paweł Król

#pragma once

#include <cstdint>

#include <sstream>
#include <string>

#include "cbmtest/6502.h"
#include "cbmtest/cbmprog.h"

class cbmsim {
 public:
  cbmsim(const std::string& program_file, const std::string& label_log);

  void init();
  void execute(std::ostringstream *log);
  cbmprog& program();
  void run(uint64_t max_cycles, std::ostringstream *log);
  InsnStatus step(std::ostringstream *log);

 private:
  cbmprog read_program(const std::string& program_file, const std::string& label_log);

  cbmprog program_;
};

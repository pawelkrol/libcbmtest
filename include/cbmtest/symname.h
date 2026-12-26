// Copyright © 2026 Paweł Król

#pragma once

#include <string>

#include "cbmtest/opcode.h"

class SymName_BRK : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_ADC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_AND : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_ASL : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BCC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BCS : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BEQ : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BIT : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BMI : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BNE : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BPL : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BVC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_BVS : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CLC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CLD : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CLI : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CLV : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CMP : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CPX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_CPY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_DEC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_DEX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_DEY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_EOR : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_INC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_INX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_INY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_JMP : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_JSR : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_LDA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_LDX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_LDY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_LSR : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_NOP : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_ORA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_PHA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_PHP : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_PLA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_PLP : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_ROL : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_ROR : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_RTI : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_RTS : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_SBC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_SEC : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_SED : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_SEI : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_STA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_STX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_STY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TAX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TAY : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TSX : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TXA : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TXS : virtual public OpCode {
 public:
  std::string symName() const override;
};

class SymName_TYA : virtual public OpCode {
 public:
  std::string symName() const override;
};

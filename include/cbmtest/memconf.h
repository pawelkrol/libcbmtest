// Copyright © 2026 Paweł Król

#pragma once

class MemConf {
 public:
  explicit MemConf(unsigned char ioRegister);

  unsigned char readFrom0000To9FFF(unsigned address, unsigned char ram[]);
  unsigned char readFromA000ToBFFF(unsigned address, unsigned char ram[], unsigned char basic[]);
  unsigned char readFromC000ToCFFF(unsigned address, unsigned char ram[]);
  unsigned char readFromD000ToDFFF(unsigned address, unsigned char ram[], unsigned char chargen[], unsigned char io[]);
  unsigned char readFromE000ToFFFF(unsigned address, unsigned char ram[], unsigned char kernal[]);

  void writeTo0000ToCFFF(unsigned address, unsigned char value, unsigned char ram[]);
  void writeToD000ToDFFF(unsigned address, unsigned char value, unsigned char ram[], unsigned char io[]);
  void writeToE000ToFFFF(unsigned address, unsigned char value, unsigned char ram[]);

 private:
  const bool charEnSignal;
  const bool hiRamSignal;
  const bool loRamSignal;

  const bool hasBasic;
  const bool hasIO;
  const bool hasChargen;
  const bool hasKernal;
};

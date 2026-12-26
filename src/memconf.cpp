// Copyright © 2026 Paweł Król

#include "cbmtest/memconf.h"

MemConf::MemConf(unsigned char ioRegister)
  : charEnSignal((ioRegister & 0x04) != 0x00),
    hiRamSignal((ioRegister & 0x02) != 0x00),
    loRamSignal((ioRegister & 0x01) != 0x00),
    hasBasic(hiRamSignal && loRamSignal),
    hasIO(charEnSignal && (hiRamSignal || loRamSignal)),
    hasChargen(!charEnSignal && (hiRamSignal || loRamSignal)),
    hasKernal(hiRamSignal) {}

unsigned char MemConf::readFrom0000To9FFF(unsigned address, unsigned char ram[]) {
  return *(ram + address);
}

unsigned char MemConf::readFromA000ToBFFF(unsigned address, unsigned char ram[], unsigned char basic[]) {
  if (hasBasic) {
    return *(basic + address - 0xa000);
  } else {
    return *(ram + address);
  }
}

unsigned char MemConf::readFromC000ToCFFF(unsigned address, unsigned char ram[]) {
  return *(ram + address);
}

unsigned char MemConf::readFromD000ToDFFF(
    unsigned address,
    unsigned char ram[],
    unsigned char chargen[],
    unsigned char io[]) {
  if (hasChargen) {
    return *(chargen + address - 0xd000);
  } else {
    if (hasIO) {
      return *(io + address - 0xd000);
    } else {
      return *(ram + address);
    }
  }
}

unsigned char MemConf::readFromE000ToFFFF(unsigned address, unsigned char ram[], unsigned char kernal[]) {
  if (hasKernal) {
    return *(kernal + address - 0xe000);
  } else {
    return *(ram + address);
  }
}

void MemConf::writeTo0000ToCFFF(unsigned address, unsigned char value, unsigned char ram[]) {
  *(ram + address) = value;
}

void MemConf::writeToD000ToDFFF(unsigned address, unsigned char value, unsigned char ram[], unsigned char io[]) {
  if (hasIO) {
    *(io + address - 0xd000) = value;
  } else {
    *(ram + address) = value;
  }
}

void MemConf::writeToE000ToFFFF(unsigned address, unsigned char value, unsigned char ram[]) {
  *(ram + address) = value;
}

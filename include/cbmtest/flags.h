// Copyright © 2026 Paweł Król

#pragma once

#include <cstdint>
#include <string>

// Status flag:
class Flag {
 public:
  virtual ~Flag() = default;

  virtual uint8_t srBits() const = 0;
};

template <typename T>
struct _Flag {
 public:
  static const T& flag() {
    static const T _flag;
    return _flag;
  }

  operator const T&() const {
    return flag();
  }

  const T& operator()() const {
    return flag();
  }
};

// Carry flag:
class _FlagCF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x01;
  };
};

// Zero flag:
class _FlagZF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x02;
  }
};

// Interrupt flag:
class _FlagIF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x04;
  }
};

// Decimal flag:
class _FlagDF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x08;
  }
};

// Break flag:
class _FlagBF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x10;
  }
};

// Overflow flag:
class _FlagOF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x40;
  }
};

// Sign flag:
class _FlagSF final : public Flag {
 public:
  uint8_t srBits() const override {
    return 0x80;
  }
};

using FlagCF = _Flag<_FlagCF>;
using FlagZF = _Flag<_FlagZF>;
using FlagIF = _Flag<_FlagIF>;
using FlagDF = _Flag<_FlagDF>;
using FlagBF = _Flag<_FlagBF>;
using FlagOF = _Flag<_FlagOF>;
using FlagSF = _Flag<_FlagSF>;

std::string statusFlags(unsigned SR);

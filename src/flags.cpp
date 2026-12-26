// Copyright © 2026 Paweł Król

#include "cbmtest/flags.h"

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <string_view>
#include <tuple>

namespace {

using FlagDef = std::tuple<const Flag&, unsigned char>;

bool getStatusFlag(unsigned SR, const Flag& flag) {
  return (SR & flag.srBits()) != 0x00;
}

}  // anonymous namespace

std::string statusFlags(unsigned SR) {
  static const auto flag_defs = std::to_array<FlagDef>({
    { FlagSF(), 'N' },
    { FlagOF(), 'V' },
    { FlagBF(), 'B' },
    { FlagDF(), 'D' },
    { FlagIF(), 'I' },
    { FlagZF(), 'Z' },
    { FlagCF(), 'C' },
  });

  std::array<unsigned char, flag_defs.size()> values{};

  std::ranges::transform(
    flag_defs,
    values.begin(),
    [&SR](const auto& flag_def) {
      const auto& [flag, symbol] = flag_def;
      return getStatusFlag(SR, flag) ? symbol : '.';
    });

  std::string_view sv{reinterpret_cast<const char*>(values.data()), values.size()};
  return std::format("{}-{}", sv.substr(0, 2), sv.substr(2));
}

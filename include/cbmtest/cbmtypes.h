// Copyright © 2026 Paweł Król

#pragma once

#include <cstdint>
#include <optional>
#include <stack>
#include <string>
#include <string_view>
#include <unordered_map>

class OpCode;

using program_labels = std::unordered_map<std::string, uint16_t>;

std::optional<std::string_view> find_program_label(program_labels& labels, uint16_t address);

typedef struct stack_frame {
  std::optional<std::string> function_name;
  uint16_t function_address;
  unsigned int current_address;
} stack_frame;

template <typename T>
class IterableStack : public std::stack<T> {
 public:
  using std::stack<T>::stack;
  auto begin() const { return this->c.rbegin(); }
  auto end() const { return this->c.rend(); }
};

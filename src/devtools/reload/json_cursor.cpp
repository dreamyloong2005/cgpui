#include "json_cursor_internal.hpp"
#include "cgpui/devtools/live_config.hpp"

#include <charconv>
#include <cmath>
#include <utility>

namespace cgpui::devtools::detail {

JsonCursor::JsonCursor(std::string_view input) : input_(input) {
  if (input_.starts_with("\xEF\xBB\xBF")) input_.remove_prefix(3);
}

void JsonCursor::fail(std::string message) const {
  std::size_t line = 1, column = 1;
  for (char c : input_.substr(0, pos_)) {
    if (c == '\n') { ++line; column = 1; }
    else ++column;
  }
  throw LiveError{line, column, std::move(message)};
}

void JsonCursor::space() {
  while (pos_ < input_.size()) {
    const char c = input_[pos_];
    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
    ++pos_;
  }
}

bool JsonCursor::consume(char token) {
  space();
  if (pos_ == input_.size() || input_[pos_] != token) return false;
  ++pos_;
  return true;
}

void JsonCursor::expect(char token) {
  if (!consume(token)) fail(std::string("expected '") + token + "'");
}

char JsonCursor::escaped() {
  if (pos_ == input_.size()) fail("unfinished escape");
  const char c = input_[pos_++];
  if (c == '"' || c == '\\' || c == '/') return c;
  if (c != 'u' || input_.size() - pos_ < 4) fail("invalid escape in token");
  unsigned code = 0;
  const auto* first = input_.data() + pos_;
  const auto result = std::from_chars(first, first + 4, code, 16);
  if (result.ec != std::errc{} || result.ptr != first + 4 || code < 32 || code > 126)
    fail("expected printable ASCII escape");
  pos_ += 4;
  return static_cast<char>(code);
}

std::string JsonCursor::string() {
  expect('"');
  std::string result;
  while (pos_ < input_.size()) {
    const char c = input_[pos_++];
    if (c == '"') return result;
    if (c < 32 || c > 126 || result.size() >= 96) fail("expected short printable ASCII token");
    result.push_back(c == '\\' ? escaped() : c);
  }
  fail("unfinished string");
}

void JsonCursor::digits() {
  const auto start = pos_;
  while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') ++pos_;
  if (pos_ == start) fail("expected decimal digits");
}

float JsonCursor::number() {
  space();
  const auto first = pos_;
  auto at = [&](char c) { return pos_ < input_.size() && input_[pos_] == c; };
  if (at('-')) ++pos_;
  if (at('0')) ++pos_;
  else digits();
  if (at('.')) { ++pos_; digits(); }
  if (at('e') || at('E')) {
    ++pos_;
    if (at('+') || at('-')) ++pos_;
    digits();
  }
  float value = 0;
  const auto parsed = std::from_chars(input_.data() + first, input_.data() + pos_, value);
  if (parsed.ec != std::errc{} || parsed.ptr != input_.data() + pos_ || !std::isfinite(value))
    fail("number outside finite float range");
  return value;
}

bool JsonCursor::boolean() {
  space();
  const auto rest = input_.substr(pos_);
  if (rest.starts_with("true")) {
    pos_ += 4;
    return true;
  }
  if (rest.starts_with("false")) {
    pos_ += 5;
    return false;
  }
  fail("expected true or false");
}

void JsonCursor::finish() {
  space();
  if (pos_ != input_.size()) fail("trailing input");
}

} // namespace cgpui::devtools::detail

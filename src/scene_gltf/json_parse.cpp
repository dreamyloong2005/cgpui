#include "json_internal.hpp"
#include "json_string_internal.hpp"

#include <charconv>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::scene3d::gltf {
namespace {

// A fractional offset such as 4294967295.0000001 rounds to an integer
// double. Classify it while the original decimal is still available.
bool exact_integer(std::string_view token) {
  int exponent = 0;
  if (const auto e = token.find_first_of("eE"); e != token.npos) {
    auto power = token.substr(e + 1);
    if (power.starts_with('+')) power.remove_prefix(1);
    const auto parsed = std::from_chars(power.data(), power.data() + power.size(), exponent);
    if (parsed.ec != std::errc{}) return false;
    token = token.substr(0, e);
  }
  const auto point = token.find('.');
  auto scale = point == token.npos ? 0 : static_cast<std::ptrdiff_t>(token.size() - point - 1);
  for (auto it = token.rbegin(); it != token.rend() && (*it == '0' || *it == '.'); ++it)
    if (*it == '0') --scale;
  return exponent >= scale;
}

struct Parser {
  std::string_view input;
  const std::stop_token& stop;
  std::size_t values = 0;

  bool take(char c) {
    if (!input.starts_with(c)) return false;
    input.remove_prefix(1);
    return true;
  }

  void space() {
    while (take(' ') || take('\t') || take('\r') || take('\n')) {
      if (input.size() % 4096 == 0) check_cancelled(stop);
    }
  }

  Json literal(std::string_view token, Json result) {
    if (!input.starts_with(token)) invalid("invalid JSON literal");
    input.remove_prefix(token.size());
    return result;
  }

  void digits() {
    const auto count = input.size();
    while (!input.empty() && input.front() >= '0' && input.front() <= '9') {
      input.remove_prefix(1);
      if (input.size() % 4096 == 0) check_cancelled(stop);
    }
    if (input.size() == count) invalid("expected a digit in JSON number");
  }

  Json number() {
    // Validate JSON grammar separately: from_chars also accepts non-JSON
    // spellings, e.g. leading zeros, a bare decimal point or NaN.
    const auto start = input.data();
    take('-');
    if (!take('0')) digits();
    if (take('.')) digits();
    if (take('e') || take('E')) {
      if (!take('+')) take('-');
      digits();
    }
    double value = 0;
    const auto parsed = std::from_chars(start, input.data(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != input.data() || !std::isfinite(value))
      invalid("JSON number outside the finite double range");
    const std::string_view token{start, input.data()};
    const auto magnitude = std::abs(value);
    const bool integer = value == 0 || (magnitude <= std::numeric_limits<std::uint32_t>::max() &&
        value == std::trunc(value) && exact_integer(token));
    // Near either unit boundary, the first significant digit distinguishes a
    // rounded-up 0.999... from a rounded-down 1.000... (also with e/E).
    const bool unit = magnitude < 1 ||
        (magnitude == 1 && (integer || token[token.find_first_not_of("-0.")] == '9'));
    return Json{Json::Number{value, value >= 0 && integer, unit}};
  }

  Json array(unsigned depth) {
    Json::Array items;
    space();
    if (!take(']')) {
      do {
        items.push_back(value(depth));
        space();
      } while (take(','));
      if (!take(']')) invalid("expected JSON array terminator");
    }
    return Json{std::move(items)};
  }

  Json object(unsigned depth) {
    Json::Object fields;
    space();
    if (!take('}')) {
      do {
        space();
        auto key = read_json_string(input, stop);
        space();
        if (!take(':')) invalid("expected colon after JSON key");
        if (!fields.emplace(std::move(key), value(depth)).second) invalid("duplicate JSON key");
        space();
      } while (take(','));
      if (!take('}')) invalid("expected JSON object terminator");
    }
    return Json{std::move(fields)};
  }

  Json value(unsigned depth) {
    if (values % 128 == 0) check_cancelled(stop);
    space();
    if (input.empty()) invalid("expected JSON value");
    // Include the root but not member names. Depth counts open containers.
    if (++values > 65536) too_large("JSON exceeds 65536 values");
    if (depth >= 32 && (input.front() == '[' || input.front() == '{'))
      too_large("JSON exceeds 32 nesting levels");
    switch (input.front()) {
      case '{': input.remove_prefix(1); return object(depth + 1);
      case '[': input.remove_prefix(1); return array(depth + 1);
      case '"': return Json{read_json_string(input, stop)};
      case 't': return literal("true", Json{true});
      case 'f': return literal("false", Json{false});
      case 'n': return literal("null", Json{nullptr});
      default: return number();
    }
  }
};

} // namespace

Json parse_json(std::string_view input, const std::stop_token& stop) {
  Parser parser{input, stop};
  auto result = parser.value(0);
  parser.space();
  if (!parser.input.empty()) invalid("trailing data after JSON value");
  return result;
}

} // namespace cgpui::scene3d::gltf

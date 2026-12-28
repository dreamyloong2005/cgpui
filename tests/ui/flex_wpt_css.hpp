#pragma once

#include "cgpui/ui/flex_css_animation.hpp"

#include <algorithm>
#include <charconv>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace flex_wpt {
namespace css_detail {

inline std::string decode(std::string_view hex) {
  if (hex == "-") return "";
  if (hex.size() % 2) throw std::runtime_error("invalid CSS input length");
  std::string text;
  for (auto i = 0U; i < hex.size(); i += 2) {
    unsigned value = 0;
    const char* end = hex.data() + i + 2;
    auto parsed = std::from_chars(end - 2, end, value, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::runtime_error("invalid CSS input");
    text.push_back(static_cast<char>(value));
  }
  return text;
}

template<class T>
T checked(cgpui::Result<T> value) {
  if (!value) throw std::runtime_error(value.error().message);
  return std::move(*value);
}

inline std::string evaluate(std::string_view op, const std::string& prop,
                            const std::vector<std::string>& args, cgpui::GridCssContext context) {
  using namespace cgpui;
  const auto& source = args.at(0);
  if (op == "animate" || op == "sample") {
    FlexCssKeyframes frame{prop, source, args.at(1), args.at(2), args.at(4) == "1",
                           args.at(5) == "1", args.at(3)};
    auto value = checked(interpolate_flex_css(frame, std::stod(args.at(6)), context));
    return op == "sample" ? "no-crash" : value;
  }
  if (op == "cascade" || op == "first_letter" || op == "first_line") {
    std::vector<FlexCssRule> cascade;
    for (const auto& declarations : args) cascade.push_back({declarations, context});
    cascade.back().first_letter = op == "first_letter";
    cascade.back().first_line = op == "first_line";
    return checked(flex_computed_value(cascade, prop));
  }
  if (args.size() != 1) throw std::runtime_error("unexpected CSS query arguments");
  if (op == "text") return checked(flex_css_text(source, context));
  if (op == "longhands" || op == "is_longhand") {
    auto keys = checked(flex_css_longhands(source, context));
    if (op == "is_longhand") return std::ranges::find(keys, prop) != keys.end() ? "true" : "false";
    std::string result;
    for (const auto& key : keys) result += (result.empty() ? "" : " ") + key;
    return result;
  }
  const bool computed = op == "computed" || op == "computed_roundtrip";
  const bool roundtrip = op == "roundtrip" || op == "computed_roundtrip";
  if (!computed && !roundtrip && op != "specified") throw std::runtime_error("unknown CSS query");
  auto value = checked(flex_css_value(source, prop, context, computed));
  if (roundtrip && (value.empty() ||
      checked(flex_css_value(prop + ":" + value, prop, context, computed)) != value))
    throw std::runtime_error("CSS value did not round-trip: " + value);
  return value;
}

} // namespace css_detail

inline std::string css_query(std::string_view request) {
  std::istringstream input{std::string(request)};
  std::string op, hex;
  cgpui::GridCssContext context;
  if (!(input >> op >> hex >> context.em >> context.container_width))
    throw std::runtime_error("incomplete CSS query");
  auto prop = css_detail::decode(hex);
  std::vector<std::string> args;
  while (input >> hex) args.push_back(css_detail::decode(hex));
  if (op == "invalid") {
    // A missing property is not evidence of correct invalid-value handling.
    css_detail::checked(cgpui::flex_css_value("", prop, context));
    return cgpui::flex_css_value(args.at(0), prop, context) ? "accepted" : "invalid";
  }
  return "ok:" + css_detail::evaluate(op, prop, args, context);
}

} // namespace flex_wpt

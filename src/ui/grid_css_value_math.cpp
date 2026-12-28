#include "grid_css_value_internal.hpp"
#include "grid_math_internal.hpp"
#include "grid_css_math_sum_internal.hpp"
#include "grid_math_hypot_internal.hpp"
#include "grid_css_steps_internal.hpp"
#include "grid_css_clamp_internal.hpp"
#include "grid_math_extrema_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_css {
namespace {

using Sum = MathSum;

Sum opaque(std::string text) {
  Sum value;
  value.functions.push_back({std::move(text), 1.F});
  return value;
}

Sum sum(Cursor& in);

Sum function(Cursor& in) {
  const auto name = lower(in.next().text);
  if (name == "clamp") return read_clamp(in, [&] { return sum(in); });
  if (name == "min" || name == "max") return read_extremum(in, name == "min", [&] { return sum(in); });
  if (in.accept(')')) return opaque(name + "()");
  const auto op = step_function(in, name);
  auto first = sum(in);
  if (op != grid_detail::Step::none) {
    Sum interval;
    if (in.accept(',')) interval = sum(in);
    else interval.terms[""] = 1;
    in.expect(')');
    const auto fixed = [](const Sum& s) { return s.number_only() || (s.simple() && s.terms.contains("px")); };
    if (!fixed(first) || !fixed(interval))
      return opaque(step_text(op, first.text(), interval.text()));
    auto& a = first.terms.begin()->second;
    a = static_cast<float>(stepped(op, a, interval.terms.begin()->second));
    return first;
  }
  bool reducible = first.simple();
  std::string call = name + "(" + first.text();
  std::vector<float> numbers;
  if (reducible) numbers.push_back(first.terms.begin()->second);
  while (in.accept(',')) {
    const auto next = sum(in);
    call += ", " + next.text();
    if (reducible && next.simple() && first.terms.begin()->first == next.terms.begin()->first)
      numbers.push_back(next.terms.begin()->second);
    else reducible = false;
  }
  in.expect(')');
  if (name == "calc") return first;
  if (!reducible) return opaque(call + ")");
  if (name == "sign" || name == "abs" || name == "hypot") {
    const auto& unit = first.terms.begin()->first;
    if (!unit.empty() && unit != "px") return opaque(call + ")");
  }
  auto& value = first.terms.begin()->second;
  if (std::ranges::any_of(numbers, [](float v) { return std::isnan(v); })) {
    if (name == "sign") first.terms = {{"", std::numeric_limits<float>::quiet_NaN()}};
    else value = std::numeric_limits<float>::quiet_NaN();
  } else if (name == "hypot") value = static_cast<float>(grid_detail::vector_length(numbers));
  else if (name == "abs") value = std::abs(value);
  else if (name == "sign") {
    const float sign = value < 0 ? -1.0F : value == 0 ? 0.0F : 1.0F;
    first.terms = {{"", sign}};
  }
  return first;
}

Sum atom(Cursor& in) {
  if (in.at(Kind::function)) return function(in);
  if (in.accept('(')) {
    auto value = sum(in);
    in.expect(')');
    return value;
  }
  Sum value;
  if (in.take("nan")) {
    value.terms[""] = std::numeric_limits<float>::quiet_NaN();
    return value;
  }
  const auto& t = in.peek();
  std::string unit;
  if (t.kind == Kind::dimension) unit = lower(t.text);
  if (t.kind == Kind::percent) unit = "%";
  if (unit == "in" || unit == "pt" || unit == "pc" || unit == "cm" ||
      unit == "mm" || unit == "q") value.terms["px"] = t.value * px_per_unit(in);
  else value.terms[unit] = t.value;
  in.next();
  return value;
}

Sum product(Cursor& in) {
  auto result = atom(in);
  while (!in.empty()) {
    const bool divide = in.accept('/');
    if (!divide && !in.accept('*')) break;
    result.product(atom(in), divide);
  }
  return result;
}

Sum sum(Cursor& in) {
  auto result = product(in);
  while (!in.empty()) {
    const bool minus = in.accept('-');
    if (!minus && !in.accept('+')) break;
    result.add(product(in), minus ? -1 : 1);
  }
  return result;
}

} // namespace

std::string math_text(Cursor& in) {
  return function(in).css();
}

} // namespace cgpui::grid_css

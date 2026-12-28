#include "grid_math_value_internal.hpp"
#include "grid_css_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_css {
using grid_detail::MathOp;

void MathValue::check(Cursor& in) const {
  // A zero interval produces NaN. Only censor it at the root (§10.9.1).
  if (std::isinf(constant) || std::isinf(percent)) in.fail("infinite math expression");
}

void MathValue::scale(float factor, bool divide) {
  if (factor == 1) return;
  if (formula.code.empty()) {
    constant = grid_detail::scale_number(constant, factor, divide);
    percent = grid_detail::scale_number(percent, factor, divide);
  } else {
    formula.code.push_back({MathOp::scale, factor});
  }
}

void MathValue::emit() {
  if (!formula.code.empty()) return;
  append(*this);
  constant = percent = 0;
}

void MathValue::append(const MathValue& other) {
  const auto& more = other.formula.code;
  if (!more.empty()) formula.code.insert(formula.code.end(), more.begin(), more.end());
  else if (other.kind == Quantity::number) formula.code.push_back({MathOp::scalar, other.constant});
  else formula.code.push_back({MathOp::length, other.constant, other.percent, 0,
                               other.has_percent, other.has_pixels});
}

void MathValue::add(const MathValue& rhs, bool minus) {
  if (formula.code.empty() && rhs.formula.code.empty()) {
    constant = grid_detail::sum_numbers(constant, rhs.constant, minus);
    percent = grid_detail::sum_numbers(percent, rhs.percent, minus);
  } else {
    emit();
    append(rhs);
    formula.code.push_back({minus ? MathOp::difference : MathOp::sum});
  }
  has_percent |= rhs.has_percent;
  has_pixels |= rhs.has_pixels;
}

void MathValue::compare(Cursor& in, MathOp op, std::span<const MathValue> rest) {
  if (rest.empty()) return;
  // Fold only when *all* operands can be compared in one unit. A later
  // argument of a different type also prevents folding an earlier pair.
  const auto pure = [](const MathValue& value) {
    return !value.has_percent || (!value.has_pixels && value.formula.code.empty());
  };
  bool reduce = pure(*this);
  for (const auto& arg : rest) {
    if (arg.kind != kind) in.fail("incompatible math arguments");
    reduce &= pure(arg) && has_percent == arg.has_percent;
  }
  if (reduce) {
    auto& a = has_percent ? percent : constant;
    const auto value = [&](const MathValue& v) { return has_percent ? v.percent : v.constant; };
    if (std::isnan(a)) return;
    for (const auto& arg : rest) {
      if (!std::isnan(value(arg))) continue;
      a = value(arg);
      return;
    }
    if (op == MathOp::clamp) a = std::max(a, std::min(value(rest[0]), value(rest[1])));
    else for (const auto& arg : rest)
      a = op == MathOp::minimum ? std::min(a, value(arg)) : std::max(a, value(arg));
    return;
  }
  emit();
  for (const auto& arg : rest) append(arg);
  formula.code.push_back({op, 0, 0, 1 + rest.size()});
  has_percent = true;
}

} // namespace cgpui::grid_css

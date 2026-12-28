#include "grid_math_value_internal.hpp"
#include "grid_css_internal.hpp"

#include <cmath>

namespace cgpui::grid_css {
using grid_detail::MathOp;

void MathValue::unary(MathOp op) {
  // Grid percentage bases are non-negative, but may be zero. abs()
  // of a pure percentage can fold, whereas sign() must wait for layout.
  if (!has_percent) {
    if (op == MathOp::absolute) constant = std::abs(constant);
    else {
      kind = Quantity::number;
      has_pixels = false;
      if (constant != 0 && !std::isnan(constant)) constant = std::copysign(1.F, constant);
    }
  } else if (op == MathOp::absolute && !has_pixels && formula.code.empty()) {
    percent = std::abs(percent);
  } else {
    emit();
    formula.code.push_back({op, 0, 0, 1});
    if (op == MathOp::sign) kind = Quantity::number;
  }
}

void MathValue::step(Cursor& in, grid_detail::Step op, const MathValue& interval) {
  if (kind != interval.kind) in.fail("incompatible stepped value types");
  if (!has_percent && !interval.has_percent) {
    constant = static_cast<float>(stepped(op, constant, interval.constant));
  } else {
    // A zero percentage basis makes even a nonzero percentage interval
    // zero. Keep the operation intact inside a larger calculation.
    emit();
    append(interval);
    formula.code.push_back({.op = MathOp::step, .arity = 2, .step = op});
    has_percent = true;
  }
  check(in);
}

void MathValue::product(Cursor& in, const MathValue& rhs, bool divide) {
  if (divide && (rhs.kind != Quantity::number || !rhs.formula.code.empty())) return quotient(in, rhs);
  if (rhs.kind != Quantity::number || (divide && rhs.constant == 0))
    in.fail("invalid scalar");
  if (rhs.formula.code.empty()) {
    if (divide && has_percent) return quotient(in, rhs);
    scale(rhs.constant, divide);
    check(in);
  } else {
    // The second operand is an unresolved dimensionless multiplier.
    // Keep numbers separate from lengths when applying CSS zoom.
    emit();
    append(rhs);
    formula.code.push_back({MathOp::product});
    has_percent = true;
  }
}

} // namespace cgpui::grid_css

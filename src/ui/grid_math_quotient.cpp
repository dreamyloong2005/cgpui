#include "grid_math_value_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

// CSS Values §10.9. Equal dimensions cancel only after resolving
// relative units. A deferred number divisor instead preserves the
// numerator's type. In both cases keep dependent operands separate:
// a percentage denominator can become zero even for a nonzero ratio.
void MathValue::quotient(Cursor& in, const MathValue& rhs) {
  const bool cancel = rhs.kind != Quantity::number;
  if (cancel && rhs.kind != kind) in.fail("incompatible types in quotient");
  if (!has_percent && !rhs.has_percent) {
    constant = grid_detail::scale_number(constant, rhs.constant, true);
    check(in);
  } else {
    emit();
    append(rhs);
    formula.code.push_back({grid_detail::MathOp::quotient});
    has_percent = true;
  }
  if (cancel) {
    kind = Quantity::number;
    has_pixels = false;
  }
}

} // namespace cgpui::grid_css

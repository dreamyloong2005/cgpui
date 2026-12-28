#include "grid_calculation_internal.hpp"

namespace cgpui::grid_detail {

// A scalar divisor may leave a repeating decimal. Keep the quotient
// for layout, but evaluate homogeneous expressions at 100px for CSSOM
// and range checking. Do not fold a number derived from percentages:
// sign(%) or a ratio of lengths may behave differently at zero.
bool Formula::pure_percentage(const GridCalculation& calc) {
  if (!calc) return false;
  const auto code = terms(calc);
  for (std::size_t i = 0; i < code.size(); ++i) {
    const auto& term = code[i];
    switch (term.op) {
      case MathOp::length:
        if (!term.percentage || term.explicit_pixels || term.pixels) return false;
        break;
      case MathOp::scalar:
        if (++i == code.size() || code[i].op != MathOp::quotient) return false;
        break;
      case MathOp::step:
        // Only a final step can censor a zero-basis NaN locally.
        return i + 1 == code.size();
      case MathOp::quotient:
      case MathOp::sign:
      case MathOp::product:
        return false;
      default: break;
    }
  }
  return true;
}

} // namespace cgpui::grid_detail

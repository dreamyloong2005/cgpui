#include "grid_calculation_internal.hpp"
#include "grid_math_decimal_internal.hpp"
#include "grid_math_hypot_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui {
using namespace grid_detail;

bool Formula::zoom(GridCalculation& calc, float factor) {
  if (!calc) return true;
  Formula scaled;
  scaled.append(calc, 0, 0, false);
  for (auto& term : scaled.code) {
    if (term.op != MathOp::length) continue;
    term.pixels *= factor;
    if (!std::isfinite(term.pixels)) return false;
  }
  calc = std::move(scaled).finish();
  return true;
}

// Only fold a standalone step on two pure percentages. At the root
// both a zero result and a censored NaN give zero on a zero basis.
std::optional<float> Formula::percentage_step() const {
  if (code.size() != 3 || code.back().op != MathOp::step) return {};
  for (const auto& arg : std::span(code).first<2>()) {
    if (arg.op != MathOp::length || !arg.percentage || arg.explicit_pixels) return {};
  }
  return static_cast<float>(stepped(code.back().step, code[0].percent, code[1].percent));
}

Decimal Formula::hundredths(const GridCalculation& calc, float basis) {
  if (!calc) return {};
  std::vector<Decimal> values;
  const auto pop = [&] {
    const auto result = values.back();
    values.pop_back();
    return result;
  };
  for (const auto& term : terms(calc)) {
    switch (term.op) {
      case MathOp::length:
        values.push_back(decimal_hundredths(term.pixels, term.percent, basis));
        break;
      case MathOp::scalar: values.push_back(decimal(term.pixels)); break;
      case MathOp::scale: values.back() = values.back().product(decimal(term.pixels)); break;
      case MathOp::absolute: values.back().value = std::abs(values.back().value); break;
      case MathOp::sign:
        if (values.back().value != 0) values.back() = {std::copysign(1., values.back().value)};
        break;
      case MathOp::step: {
        const auto interval = pop();
        values.back() = stepped(term.step, values.back(), interval);
        break;
      }
      case MathOp::product:
      case MathOp::quotient:
      case MathOp::sum:
      case MathOp::difference: {
        const auto rhs = pop();
        if (term.op == MathOp::product || term.op == MathOp::quotient)
          values.back() = values.back().product(rhs, term.op == MathOp::quotient);
        else values.back().add(rhs, term.op == MathOp::sum ? 1 : -1);
        break;
      }
      case MathOp::hypotenuse: {
        const double result = vector_length(std::span(values).last(term.arity), [](Decimal v) { return v.number(); });
        values.resize(values.size() - term.arity + 1);
        values.back() = {result};
        break;
      }
      case MathOp::minimum:
      case MathOp::maximum: {
        for (std::size_t i = 1; i < term.arity; ++i) {
          const auto rhs = pop();
          values.back() = term.op == MathOp::minimum ? std::min(values.back(), rhs)
                                                     : std::max(values.back(), rhs);
        }
        break;
      }
      case MathOp::clamp: {
        const auto high = pop(), center = pop();
        values.back() = std::max(values.back(), std::min(center, high));
        break;
      }
    }
    // All remaining operations propagate NaN. The top-level result is
    // therefore zero; do not continue with a locally substituted zero.
    if (std::isnan(values.back().value)) return {};
  }
  // CSS Values §10.9.1: censor infinities only at the top level,
  // identically for auto-repeat counting and the final used tracks.
  constexpr Decimal limit{100.0 * std::numeric_limits<float>::max()};
  return std::clamp(values.back(), Decimal{-limit.value}, limit);
}

float GridCalculation::resolve(float basis) const {
  return static_cast<float>(Formula::hundredths(*this, basis).number() / 100);
}

} // namespace cgpui

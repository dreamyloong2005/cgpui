#include "grid_math_steps_internal.hpp"
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {
namespace {

// CSS Values §10.3. Use a remainder rather than rounding a/b: a large
// quotient can lose both the fraction and the direction of the nearest tie.
double apply(Step op, double a, double b) {
  constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
  if (b == 0 || std::isnan(a) || std::isnan(b)) return nan;
  if (op == Step::mod || op == Step::rem) {
    if (std::isinf(a)) return nan;
    if (op == Step::rem) return std::fmod(a, b);
    if (std::isinf(b) && std::signbit(a) != std::signbit(b)) return nan;
    const double r = std::fmod(a, b);
    if (r == 0) return std::copysign(0., b);
    return std::signbit(r) == std::signbit(b) ? r : b + r;
  }
  if (std::isinf(a)) return std::isinf(b) ? nan : a;
  const double r = std::fmod(a, b);
  if (r == 0) return a;
  const double toward_zero = std::copysign(a - r, a);
  const double interval = std::abs(b);
  const bool away = op == Step::up ? a > 0 : op == Step::down ? a < 0 :
      op == Step::nearest && (a > 0 ? r >= interval / 2 : -r > interval / 2);
  return away ? toward_zero + std::copysign(interval, a) : toward_zero;
}

} // namespace

Decimal stepped(Step op, Decimal a, Decimal b) {
  common_scale(a, b);
  return {apply(op, a.value, b.value), a.scale};
}

double stepped(Step op, float a, float b) {
  return stepped(op, decimal(a), decimal(b)).number();
}

} // namespace cgpui::grid_detail

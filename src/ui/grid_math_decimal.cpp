#include "grid_math_decimal_internal.hpp"

#include <cmath>

namespace cgpui::grid_detail {

// Recover the shortest decimal places which reproduce the input float
// exactly. Never round a wider intermediate to float to find a match.
Decimal decimal(float v) {
  if (std::trunc(v) == v) return {v};
  for (double scale = 10; scale <= 1e15; scale *= 10) {
    const double n = std::round(v * scale);
    if (static_cast<float>(n / scale) == v) return {n, scale};
  }
  return {v};
}

Decimal decimal_hundredths(float pixels, float percent, float basis) {
  auto px = decimal(pixels);
  px.value *= 100;
  if (percent && basis) px.add(decimal(percent).product(decimal(basis)));
  return px;
}

float scale_number(float v, float factor, bool divide) {
  return static_cast<float>(decimal(v).product(decimal(factor), divide).number());
}

float sum_numbers(float a, float b, bool subtract) {
  auto sum = decimal(a);
  sum.add(decimal(b), subtract ? -1 : 1);
  return static_cast<float>(sum.number());
}

} // namespace cgpui::grid_detail

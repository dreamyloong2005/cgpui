#include "grid_math_decimal_internal.hpp"

#include <cmath>
#include <cstdint>
#include <numeric>

namespace cgpui::grid_detail {
namespace {

constexpr double limit = 0x1p53;

double factor(double a, double b) {
  return static_cast<double>(std::gcd(static_cast<std::int64_t>(a), static_cast<std::int64_t>(b)));
}

Decimal reduced(double n, double d) {
  if (d == 1) return {n};
  if (!(d > 0 && d < limit && std::abs(n) < limit && std::trunc(n) == n)) return {n / d};
  const double g = factor(n, d);
  return {n / g, d / g};
}

} // namespace

double Decimal::number() const { return value / scale; }
bool Decimal::operator<(Decimal other) const { return number() < other.number(); }

void common_scale(Decimal& a, Decimal& b) {
  if (a.scale == b.scale) return;
  const double g = factor(a.scale, b.scale);
  const double d = a.scale * (b.scale / g);
  const double x = a.value * (b.scale / g), y = b.value * (a.scale / g);
  if (d < limit && std::abs(x) < limit && std::abs(y) < limit) {
    a = {x, d};
    b = {y, d};
  } else {
    a = {a.number()};
    b = {b.number()};
  }
}

Decimal Decimal::product(Decimal other, bool divide) const {
  if (divide) {
    if (!other.value || !std::isfinite(other.value)) return {number() / other.number()};
    if (other.value < 0) other = {-other.scale, -other.value};
    else other = {other.scale, other.value};
  }
  if (other.scale != std::trunc(other.scale)) return {number() * other.number()};
  const double n = value * other.value, d = scale * other.scale;
  if (std::abs(n) >= limit || d >= limit) return {number() * other.number()};
  return reduced(n, d);
}

void Decimal::add(Decimal term, int copies) {
  if (!term.value) return;
  common_scale(*this, term);
  *this = reduced(value + term.value * copies, scale);
}

double Decimal::ratio(Decimal divisor) const {
  return product(divisor, true).number();
}

} // namespace cgpui::grid_detail

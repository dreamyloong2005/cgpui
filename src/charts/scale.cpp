#include "cgpui/charts/scale.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace cgpui::charts {
namespace {

constexpr double limit = std::numeric_limits<double>::max();

double saturate(double v) {
  return std::clamp(v, -limit, limit);
}

double tick_step(Range range, double divisions) {
  const double width = range.high - range.low;
  const double raw = std::isfinite(width) ? width / divisions
                                         : range.high / divisions - range.low / divisions;
  if (!std::isfinite(raw) || raw <= 0) return 0;
  const double decade = std::pow(10.0, std::floor(std::log10(raw)));
  if (decade == 0) return raw;
  const double units = raw / decade;
  const double multiple = units < 1.5 ? 1 : units < 3.5 ? 2 : units < 7.5 ? 5 : 10;
  return multiple * decade;
}

} // namespace

Scale::Scale(Range domain) {
  if (!std::isfinite(domain.low) || !std::isfinite(domain.high)) return;
  if (domain.high < domain.low) std::swap(domain.low, domain.high);
  if (domain.low == domain.high) {
    const auto pad = domain.low == 0 ? 1.0 :
        std::max(std::abs(domain.low) * 0.05, std::numeric_limits<double>::denorm_min());
    domain.low = saturate(domain.low - pad);
    domain.high = saturate(domain.high + pad);
  }
  domain_ = domain;
}

Range Scale::domain() const { return domain_; }

double Scale::unit(double value) const {
  if (!std::isfinite(value)) return 0;
  const auto [lo, hi] = domain_;
  const double width = hi - lo;
  const double delta = value - lo;
  if (std::isfinite(width) && std::isfinite(delta)) return saturate(delta / width);
  // Also works where long double is not wider than double (MSVC).
  return saturate((value * 0.5 - lo * 0.5) / (hi * 0.5 - lo * 0.5));
}

double Scale::value(double unit) const {
  const auto [lo, hi] = domain_;
  if (!std::isfinite(unit) || unit == 0) return lo;
  if (unit == 1) return hi;
  const double width = hi - lo;
  if (!std::isfinite(width)) return saturate(std::lerp(lo, hi, unit));
  return saturate(std::fma(unit, width, lo));
}

std::vector<double> Scale::ticks(std::size_t target) const {
  if (!target) return {};
  const auto [lo, hi] = domain_;
  if (target == 1) return {std::midpoint(lo, hi)};
  const auto divisions = std::min<std::size_t>(target, 128) - 1;
  const auto step = tick_step(domain_, static_cast<double>(divisions));
  if (!(step > 0) || !std::isfinite(step)) return {lo, hi};

  // Compute each tick from its integer index. Repeated addition can drift or
  // stall completely when the step is smaller than an ULP at the lower edge.
  const double base = std::floor(lo / step);
  if (std::abs(base) >= 0x1p53) return {lo, hi};
  std::vector<double> result;
  for (std::size_t i = 0; i <= 2 * divisions + 2; ++i) {
    const auto tick = (base + static_cast<double>(i)) * step;
    if (tick > std::nextafter(hi, limit)) break;
    if (tick < std::nextafter(lo, -limit)) continue;
    const auto bounded = std::clamp(tick, lo, hi);
    if (result.empty() || result.back() < bounded) result.push_back(bounded);
  }
  if (result.size() < 2) return {lo, hi};
  return result;
}

} // namespace cgpui::charts

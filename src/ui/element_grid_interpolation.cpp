#include "cgpui/ui/grid_layout.hpp"

#include "element_grid_interpolation_internal.hpp"
#include "grid_calculation_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui {

bool grid_detail::GridMix::use_to() const {
  return additive || progress >= 0.5F;
}

float grid_detail::GridMix::number(float a, float b) const {
  constexpr double bound = std::numeric_limits<float>::max();
  const double value = additive ? static_cast<double>(a) + b
      : std::lerp(static_cast<double>(a), static_cast<double>(b), static_cast<double>(progress));
  return static_cast<float>(std::clamp(value, -bound, bound));
}

GridCalculation grid_detail::GridMix::calculation(const GridCalculation& a, float x, float p,
                                                  const GridCalculation& b, float y, float q) const {
  // Combine the unresolved functions, not their values at an arbitrary basis.
  Formula result;
  result.append(a, x, p, p != 0);
  if (!additive) result.code.push_back({MathOp::scale, 1 - progress});
  result.append(b, y, q, q != 0);
  if (!additive) result.code.push_back({MathOp::scale, progress});
  result.code.push_back({MathOp::sum});
  return std::move(result).finish();
}

namespace {

GridTemplate combine(const GridTemplate& a, const GridTemplate& b, grid_detail::GridMix mix) {
  // Auto-flow, template areas and line names are discrete. Both explicit
  // and implicit track lists combine their compatible sizing functions.
  auto out = mix.use_to() ? b : a;
  mix_tolerance(out, a, b, mix);
  mix_tracks(out, a, b, mix, true);
  mix_tracks(out, a, b, mix, false);
  const auto gap = [mix](auto& pixels, auto& percent, auto& calc,
                         auto x1, auto p1, const auto& a, auto x2, auto p2, const auto& b) {
    if ((!x1 && !p1 && !a) || (!x2 && !p2 && !b)) return;
    if (a || b) {
      calc = mix.calculation(a, x1.value_or(0), p1.value_or(0), b, x2.value_or(0), p2.value_or(0));
      pixels.reset();
      percent = 0.0F;
      return;
    }
    const float px = mix.number(x1.value_or(0), x2.value_or(0));
    pixels = p1 || p2 ? px : std::max(0.0F, px);
    if (p1 || p2) percent = mix.number(p1.value_or(0), p2.value_or(0));
  };
  gap(out.row_gap, out.row_gap_percent, out.row_gap_calculation,
      a.row_gap, a.row_gap_percent, a.row_gap_calculation,
      b.row_gap, b.row_gap_percent, b.row_gap_calculation);
  gap(out.column_gap, out.column_gap_percent, out.column_gap_calculation,
      a.column_gap, a.column_gap_percent, a.column_gap_calculation,
      b.column_gap, b.column_gap_percent, b.column_gap_calculation);
  return out;
}

} // namespace

GridTemplate interpolate_grid(const GridTemplate& from, const GridTemplate& to, float progress) {
  if (!std::isfinite(progress)) return progress > 0 ? to : from;
  return combine(from, to, {progress, false});
}

GridTemplate add_grid(const GridTemplate& underlying, const GridTemplate& value) {
  return combine(underlying, value, {1, true});
}

GridPlacement interpolate_grid_placement(const GridPlacement& from, const GridPlacement& to,
                                         float progress) {
  if (!std::isfinite(progress)) return progress > 0 ? to : from;
  auto result = progress < 0.5F ? from : to;
  // Line placement is discrete even when both endpoints are integers.
  // The separate order property uses integer interpolation (ties go up).
  const double order = std::lerp(static_cast<double>(from.order), static_cast<double>(to.order),
                                 static_cast<double>(progress));
  result.order = static_cast<int>(std::clamp<double>(std::floor(order + 0.5),
      std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
  return result;
}

} // namespace cgpui

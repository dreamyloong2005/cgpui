#include "element_grid_interpolation_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

using Kind = GridTrack::Kind;

struct Breadth {
  Kind kind;
  float value;
  float offset;
  GridCalculation calculation;
};

Breadth blend(Breadth a, Breadth b, GridMix mix) {
  if (a.kind == b.kind) {
    if (a.calculation || b.calculation)
      return {a.kind, 0, 0, mix.calculation(a.calculation, a.offset, a.value,
                                            b.calculation, b.offset, b.value)};
    float value = mix.number(a.value, b.value);
    // A negative coefficient in calc() can become positive once the
    // percentage basis is known. Only clamp standalone dimensions here.
    if (a.kind != Kind::percentage && a.kind != Kind::fit_percent)
      value = std::max(0.0F, value);
    return {a.kind, value, mix.number(a.offset, b.offset)};
  }
  const auto mixed = [&](Kind px, Kind percent) {
    return (a.kind == px && b.kind == percent) || (b.kind == px && a.kind == percent);
  };
  if (mixed(Kind::pixels, Kind::percentage) || mixed(Kind::fit_content, Kind::fit_percent)) {
    const bool fit = a.kind == Kind::fit_content || a.kind == Kind::fit_percent;
    const auto percent = fit ? Kind::fit_percent : Kind::percentage;
    if (a.kind != percent) a = {percent, 0, a.value};
    if (b.kind != percent) b = {percent, 0, b.value};
    return blend(a, b, mix);
  }
  return mix.use_to() ? b : a;
}

} // namespace

GridTrack mix_track(GridTrack a, GridTrack b, GridMix mix) {
  const bool pair = a.kind == Kind::minmax;
  if (pair != (b.kind == Kind::minmax)) return mix.use_to() ? b : a;
  const auto upper = blend({pair ? a.maximum : a.kind, a.value, a.offset, a.calculation},
                           {pair ? b.maximum : b.kind, b.value, b.offset, b.calculation}, mix);
  if (pair) {
    const auto lower = blend({a.minimum, a.lower, a.lower_offset, a.lower_calculation},
                             {b.minimum, b.lower, b.lower_offset, b.lower_calculation}, mix);
    a.minimum = lower.kind;
    a.lower = lower.value;
    a.lower_offset = lower.offset;
    a.lower_calculation = lower.calculation;
    a.maximum = upper.kind;
  } else {
    a.kind = upper.kind;
  }
  a.value = upper.value;
  a.offset = upper.offset;
  a.calculation = upper.calculation;
  // The selected endpoint owns the repeat wrapper. The same computed
  // function may instead live inside a GridRepeat at the other endpoint.
  if (mix.use_to()) a.repetitions = b.repetitions;
  return a;
}

void mix_tolerance(GridTemplate& out, const GridTemplate& a, const GridTemplate& b, GridMix mix) {
  if (!a.lanes || !b.lanes || !out.lanes) return;
  const auto& start = *a.lanes;
  const auto& end = *b.lanes;
  if (start.infinite || end.infinite || start.tolerance.kind == Kind::automatic ||
      end.tolerance.kind == Kind::automatic) return;
  out.lanes->tolerance = mix_track(start.tolerance, end.tolerance, mix);
}

} // namespace cgpui::grid_detail

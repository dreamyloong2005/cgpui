#include "element_grid_repeat_measure_internal.hpp"
#include "element_grid_internal.hpp"
#include "grid_calculation_internal.hpp"
#include "grid_repeat_order_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

std::optional<float> basis(const AxisSpec& axis) {
  if (axis.available) return axis.available;
  return axis.repeat_max ? axis.repeat_max : axis.repeat_min;
}

// §7.2.3.2 compares the entire list before rounding the repetition count.
// Work in hundredths of a px (without quantizing): 4% of 27px costs
// exactly 108 units, not a rounded float of 1.08px multiplied 25 times.
Decimal length(float percent, float pixels, const GridCalculation& calc, float size) {
  const auto cost = calc ? Formula::hundredths(calc, size) : decimal_hundredths(pixels, percent, size);
  return std::isfinite(cost.value) && cost.value > 0 ? cost : Decimal{};
}

Decimal gap(const AxisSpec& axis) {
  if (!axis.gap_calculation && axis.gap_percent == 0) return decimal_hundredths(axis.gap);
  return length(axis.gap_percent, axis.gap_offset, axis.gap_calculation, basis(axis).value_or(0));
}

Decimal repeat_width(const AxisSpec& axis, const GridTrack& t) {
  const auto size = basis(axis);
  const auto cost = [&](GridTrack::Kind kind, float value, float offset, const GridCalculation& calc) {
    if (kind == GridTrack::Kind::percentage && size) return length(value, offset, calc, *size);
    return kind == GridTrack::Kind::pixels ? decimal_hundredths(positive(value)) : Decimal{};
  };
  if (t.kind != GridTrack::Kind::minmax) return cost(t.kind, t.value, t.offset, t.calculation);
  return std::max(cost(t.minimum, t.lower, t.lower_offset, t.lower_calculation),
                  cost(t.maximum, t.value, t.offset, t.calculation));
}

} // namespace

RepeatMeasure::RepeatMeasure(const AxisSpec& axis, std::span<const GridTrack> list,
                             std::span<const GridRepeat> groups, const RepeatOrder& order)
    : axis_(axis) {
  using Mode = GridTrack::Repeat;
  // Ordinary templates have no rounding decision to make. In particular,
  // avoid evaluating every formula a second time in the fixed-list case.
  if (std::ranges::none_of(list, [](const auto& t) { return t.repeat_mode != Mode::fixed; }) &&
      std::ranges::none_of(groups, [](const auto& g) { return g.mode != Mode::fixed; })) return;
  gutter_ = gap(axis);
  remaining_.add(decimal_hundredths(basis(axis).value_or(0)));
  remaining_.add(gutter_); // Charge a gutter on every track, including the last.
  const auto subtract = [&](const GridTrack& t, int count) {
    remaining_.add(repeat_width(axis, t), -count);
    remaining_.add(gutter_, -count);
  };
  for (const auto& t : list) {
    if (t.repeat_mode == Mode::fixed) subtract(t, std::max(t.repetitions, 1));
  }
  for (std::size_t i = 0; i < order.size(); ++i) {
    const auto& g = groups[order[i]];
    if (g.mode != Mode::fixed) continue;
    for (const auto& t : g.tracks) subtract(t, std::max(g.count, 1));
  }
}

int RepeatMeasure::count(std::span<const GridTrack> pattern) const {
  Decimal cost;
  for (std::size_t i = 0; i < pattern.size(); ++i) {
    auto size = repeat_width(axis_, pattern[i]);
    if (i < axis_.hypothetical_repeat.size())
      size = std::max(size, decimal_hundredths(axis_.hypothetical_repeat[i]));
    cost.add(std::max(Decimal{100}, size)); // UA floor of 1px on auto-repeated tracks.
    cost.add(gutter_);
  }
  // One extra copy distinguishes a truncated repeat from an exact
  // fit on the last retained line. No dropped track is materialized.
  const double copies = std::clamp(remaining_.ratio(cost), 1.0, double(track_limit + 1));
  return static_cast<int>(axis_.available || axis_.repeat_max ? std::floor(copies) : std::ceil(copies));
}

} // namespace cgpui::grid_detail

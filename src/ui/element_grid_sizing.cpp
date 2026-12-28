#include "element_grid_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::grid_detail {
namespace {
using Kind = GridTrack::Kind;

Kind normalize(Kind function, bool definite) {
  if (function != Kind::percentage) return function;
  return definite ? Kind::pixels : Kind::automatic;
}

// CSS Grid §12.5: a single-track auto minimum is the item's minimum
// contribution, not necessarily its min-content size.
void single(Sizing& s, const Contribution& item, SizingMode mode) {
  if (s.collapsed) return;
  if (s.minimum == Kind::automatic) {
    const float cap = s.maximum == Kind::pixels ? s.limit : s.cap;
    const float suggestion = std::min(item.min_content, item.transfer_cap);
    const float automatic = s.maximum == Kind::pixels ? std::min(s.limit, suggestion) : suggestion;
    const float minimum = item.minimum >= 0 ? item.minimum : std::max(item.outer_floor, automatic);
    const float limited = std::min(cap, item.min_content);
    s.base = std::max(s.base, mode == SizingMode::layout
        ? minimum : std::max(minimum, limited));
  } else if (s.minimum == Kind::min_content) {
    s.base = std::max(s.base, item.min_content);
  } else if (s.minimum == Kind::max_content) {
    s.base = std::max(s.base, item.max_content);
  }
  if (s.maximum == Kind::min_content) s.limit = std::max(s.limit, item.min_content);
  if (s.maximum == Kind::automatic || s.maximum == Kind::max_content)
    s.limit = std::max(s.limit, std::min(s.cap, item.max_content));
  s.limit = std::max(s.limit, s.base);
  s.unbounded = false;
}

void resolve_intrinsic(std::span<Sizing> sizing, std::span<const Contribution> items,
                       float gap, SizingMode mode) {
  while (!items.empty() && items.front().range.span == 1 && !items.front().flexible) {
    single(sizing[items.front().range.start], items.front(), mode);
    items = items.subspan(1);
  }
  while (!items.empty() && !items.front().flexible) {
    std::size_t count = 1;
    while (count < items.size() && !items[count].flexible &&
           items[count].range.span == items.front().range.span) ++count;
    resolve_spans(sizing, items.first(count), gap, mode);
    items = items.subspan(count);
  }
  if (!items.empty()) resolve_spans(sizing, items, gap, mode);
  if (mode == SizingMode::max_content) intrinsic_flex(sizing, items, gap);
}

void reset(std::span<Sizing> sizing, std::span<const GridTrack> tracks,
           std::optional<float> available) {
  for (std::size_t i = 0; i < sizing.size(); ++i) {
    if (!sizing[i].collapsed) sizing[i] = initialize(tracks[i], available);
  }
}

} // namespace

float positive(float value) {
  return std::isfinite(value) ? std::max(0.0F, value) : 0.0F;
}

float breadth(Kind kind, float value, std::optional<float> available, float offset,
              const GridCalculation& calculation) {
  if (kind == Kind::pixels) return positive(value);
  if (kind == Kind::percentage && available && calculation) return positive(calculation.resolve(*available));
  if (kind == Kind::percentage && available)
    return positive(static_cast<float>(static_cast<double>(value) * *available / 100 + offset));
  return 0;
}

Sizing initialize(GridTrack t, std::optional<float> available) {
  const bool pair = t.kind == Kind::minmax;
  const auto lower = pair ? t.minimum : t.kind;
  const auto upper = pair ? t.maximum : t.kind;
  Sizing s;
  s.minimum = normalize(lower, available.has_value());
  s.maximum = normalize(upper, available.has_value());
  if (lower == Kind::fraction) s.minimum = Kind::pixels;
  if (upper == Kind::fit_content || upper == Kind::fit_percent) {
    s.minimum = Kind::automatic;
    s.maximum = Kind::max_content;
    if (upper == Kind::fit_content) s.cap = positive(t.value);
    else if (available) s.cap = breadth(Kind::percentage, t.value, available, t.offset, t.calculation);
  }
  s.base = breadth(lower, pair ? t.lower : t.value, available,
                   pair ? t.lower_offset : t.offset, pair ? t.lower_calculation : t.calculation);
  s.limit = std::max(s.base, breadth(upper, t.value, available, t.offset, t.calculation));
  s.unbounded = s.maximum != Kind::pixels;
  s.flex = upper == Kind::fraction ? positive(t.value) : 0;
  s.stretch = s.maximum == Kind::automatic;
  return s;
}

void Axis::measure(std::vector<Contribution> contributions) {
  for (auto& c : contributions) {
    const auto span = std::span(sizing).subspan(c.range.start, c.range.span);
    c.flexible = std::ranges::any_of(span, [](const Sizing& s) {
      return s.maximum == Kind::fraction;
    });
  }
  // All spans crossing flexible tracks form a single final group.
  std::ranges::sort(contributions, {}, [](const Contribution& c) {
    return std::pair{c.flexible, c.range.span};
  });
  resolve_intrinsic(sizing, contributions, gap,
                    definite ? SizingMode::layout : SizingMode::max_content);
  if (!definite) intrinsic_items = std::move(contributions);
}

float Axis::min_extent(SizingMode mode) const {
  auto minimum = sizing;
  if (!definite) {
    reset(minimum, tracks, {});
    resolve_intrinsic(minimum, intrinsic_items, gap, mode);
  }
  double result = gutter_size();
  for (const auto& track : minimum) result += track.base;
  return static_cast<float>(result);
}

void Axis::resolve_percentages(float available) {
  // The intrinsic pass broke percentage cycles using auto and zero gutters.
  // Resolve the original sizing functions again, including fit-content(%),
  // without remeasuring children or propagating intrinsic constraints.
  if (gap_calculation) gap = positive(gap_calculation.resolve(available));
  else if (percent != 0) gap = positive(available * percent / 100 + gap_offset);
  reset(sizing, tracks, available);
  resolve_intrinsic(sizing, intrinsic_items, gap, SizingMode::layout);
}

} // namespace cgpui::grid_detail

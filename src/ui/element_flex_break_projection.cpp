#include "element_flex_breaks_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

void project_breaks(std::span<const Band> bands, const FragmentSlots& slots, float total,
                    bool reverse, FlexBreak inside, FlexBreak& before, FlexBreak& after,
                    std::vector<FlexBreakpoint>& points) {
  const auto cut = [&](float end, float next, FlexBreak value) {
    const auto a = slots.origin + (reverse ? slots.extent - next : end);
    const auto b = slots.origin + (reverse ? slots.extent - end : next);
    if (a <= 0 || b >= total) {
      auto& edge = (a <= 0) != reverse ? before : after;
      edge = std::max(edge, value);
      return;
    }
    if (a > b || !std::isfinite(a + b)) return;
    if (!points.empty()) {
      auto& prev = points.back();
      if (a <= prev.offset + prev.gutter) {
        prev.rule = std::max(prev.rule, value);
        prev.gutter = std::max(prev.gutter, b - prev.offset);
        return;
      }
    }
    points.push_back({a, b-a, value});
  };
  // Class C opportunities only exist when there is space between the
  // line and content edge. Never discard a border or padding as a gutter.
  const auto low = reverse ? slots.extent - bands.back().end : bands.front().start;
  const auto high = reverse ? slots.extent - bands.front().start : bands.back().end;
  if (low > 0) {
    const auto edge = reverse ? bands.back().end : bands.front().start;
    cut(edge, edge, inside);
  }
  for (std::size_t i = 1; i < bands.size(); ++i) {
    const auto j = reverse ? bands.size()-i : i;
    const auto& left = bands[j-1];
    const auto& right = bands[j];
    cut(std::min(left.end, right.start), right.start, std::max({inside, left.after, right.before}));
  }
  if (high < slots.extent) {
    const auto edge = reverse ? bands.front().start : bands.back().end;
    cut(edge, edge, inside);
  }
}

} // namespace cgpui::flex_detail

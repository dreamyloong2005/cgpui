#include "element_flex_css_internal.hpp"
#include "element_flex_balance_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

std::vector<Line> break_lines(std::span<const Item> items, const Context& ctx, bool struts) {
  if (items.empty()) return {};
  if (ctx.style.wrap == FlexWrap::nowrap) return {{0, items.size()}};
  const double capacity = ctx.axes.main.horizontal ? ctx.content.width : ctx.content.height;
  const double gap = std::max(0.0F, ctx.gap);
  std::vector<double> sizes;
  if (ctx.style.balance) sizes.reserve(items.size());
  std::vector<Line> lines;
  std::size_t first = 0;
  double used = 0;
  bool occupied = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    // §9.4: keep struts in this line's range, but add neither size nor
    // gap. The balancing prefix adds one gap per entry, so cancel it.
    if (struts && items[i].props.collapsed) {
      if (ctx.style.balance) sizes.push_back(-gap);
      continue;
    }
    const auto& m = items[i].lengths;
    double size = static_cast<double>(m.hypothetical) + m.outer_extra;
    if (!std::isfinite(size)) size = 0;
    // Flexbox 2 §9.3 floors negative outer sizes only for balancing, never
    // during normal wrapping or the subsequent flexible length calculation.
    if (ctx.style.balance) {
      size = std::max(0.0, size);
      sizes.push_back(size);
    }
    const double requested = used + (occupied ? gap : 0) + size;
    if (i != first && static_cast<float>(requested) > capacity) {
      lines.push_back({first, i});
      first = i;
    }
    used = i == first ? size : requested;
    occupied = true;
    // A single oversized item always makes progress. Exact fits, however,
    // can still collect zero-sized items at the same main position.
    if (static_cast<float>(used) > capacity) {
      lines.push_back({first, i + 1});
      first = i + 1;
      used = 0;
      occupied = false;
    }
  }
  if (first < items.size()) lines.push_back({first, items.size()});
  if (ctx.style.balance) {
    const auto minimum = static_cast<std::size_t>(std::max(ctx.style.line_count, 1));
    const auto count = std::clamp(minimum, lines.size(), items.size());
    if (count > 1) balance_lines(sizes, gap, capacity, count, lines);
  }
  return lines;
}

} // namespace cgpui::flex_detail

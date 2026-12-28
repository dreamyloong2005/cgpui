#include "element_flex_css_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

float visible_intrinsic_main(std::span<const Item> items, const Context& ctx, float available,
                             GridItemSizing keyword) {
  const auto visible = [](const auto& item) { return !item.props.collapsed; };
  if (std::ranges::all_of(items, visible)) return intrinsic_main(items, ctx, available, keyword);
  std::vector<Item> active;
  for (const auto& item : items) if (visible(item)) active.push_back(item);
  return intrinsic_main(active, ctx, available, keyword);
}

std::vector<Line> sized_lines(std::vector<Item>& items, const Context& ctx) {
  auto lines = break_lines(items, ctx);
  for (auto& line : lines) size_line(items, line, ctx);
  if (std::ranges::none_of(items, [](const auto& i) { return i.props.collapsed; })) return lines;
  // §9.4 steps 3–4: align-content has already stretched the original lines
  // when we record their struts. Only definite cross space participates.
  const auto cross = extent(ctx.definite, ctx.axes.cross);
  const auto align = ctx.style.align_content;
  if (std::isfinite(cross) && !lines.empty() &&
      (align == FlexAlign::stretch || align == FlexAlign::normal)) {
    float free = cross - ctx.line_gap * static_cast<float>(lines.size() - 1);
    for (const auto& line : lines) free -= line.cross;
    if (free > 0) for (auto& line : lines) line.cross += free / static_cast<float>(lines.size());
  }
  // §4.4: remember the old line height, not just the collapsed child's height.
  for (const auto& line : lines) {
    for (auto i = line.begin; i < line.end; ++i) {
      if (!items[i].props.collapsed) continue;
      items[i].node->place_layout({});
      items[i].cross_size = line.cross;
    }
  }
  // Collect zero-size struts before removing them. A strut after an
  // oversized item is on the next line, which can otherwise be empty.
  lines = break_lines(items, ctx, true);
  std::vector<Item> visible;
  visible.reserve(items.size());
  for (auto& line : lines) {
    const auto begin = visible.size();
    for (auto i = line.begin; i < line.end; ++i) {
      if (items[i].props.collapsed) line.cross = std::max(line.cross, items[i].cross_size);
      else visible.push_back(items[i]);
    }
    line.begin = begin;
    line.end = visible.size();
    size_line(visible, line, ctx);
  }
  // An auto-width column is measured again with its frozen inline size.
  if (!ctx.axes.cross.inline_axis || std::isfinite(extent(ctx.content, ctx.axes.cross)))
    items = std::move(visible);
  return lines;
}

} // namespace cgpui::flex_detail

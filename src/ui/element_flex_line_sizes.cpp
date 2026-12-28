#include "element_flex_css_internal.hpp"
#include "element_flex_block_internal.hpp"
#include "element_flex_ratio_internal.hpp"

#include "element_grid_layout_internal.hpp"
#include "element_flex_widget_internal.hpp"
#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

float cross_room(const Context& ctx, const Dimension& d) {
  const float count = static_cast<float>(std::max(1, ctx.style.line_count));
  const auto space = extent(ctx.definite, ctx.axes.cross);
  return std::max(0.f, (space - (count - 1) * ctx.line_gap) / count - d.margin.sum());
}

namespace {

void remeasure(Item& item, const Context& ctx) {
  auto probe = ctx.input;
  const auto [main, cross] = ctx.axes;
  const auto& c = item.cross;
  const auto& m = c.margin;
  probe.constraints = {physical(main, item.main_size, 0), physical(main, item.main_size, indefinite)};
  auto value = c.preferred;
  if (!value && item.table_cross) value = item.table_cross;
  if (!value && item.ratio > 0) value = ratio_cross(item, ctx);
  if (!value) {
    const auto* e = grid_detail::unwrap(item.node);
    if (item.props.containment.contains_size(cross.inline_axis)) value = 0.f;
    else if (const auto* block = plain_block(e)) {
      const auto room = item.main_size - item.main.inset;
      const auto sizes = block_content(*block, cross, room, probe);
      value = c.keyword == GridItemSizing::min_content ? sizes.minimum : sizes.maximum;
      if (sizes.inline_axis && (c.keyword == GridItemSizing::automatic ||
                                c.keyword == GridItemSizing::fit_content))
        value = std::clamp(cross_room(ctx, c) - c.inset, sizes.minimum, sizes.maximum);
    } else {
      child_percentage_basis(probe, item, ctx);
      const auto* s = grid_detail::box_style(e);
      widget_constraints(probe, e, item, ctx);
      const auto* nested = dynamic_cast<const FlexElement*>(e);
      const auto parent = current_block(ctx);
      if (nested && nested->css_style()) probe.positioned_block = &parent;
      auto size = item.node->layout(probe).size;
      const float extra = nested && nested->css_style() ? c.inset :
          dynamic_cast<const GridElement*>(e) ? c.inset + m.sum() :
          s ? sides(s->margin, cross).sum() + sides(s->padding, cross).sum() : 0;
      value = std::max(0.f, extent(size, cross) - extra);
    }
  }
  item.cross_size = std::clamp(*value, c.low, c.high) + c.inset;
  if (!m.auto_before && !m.auto_after &&
      (item.align == FlexAlign::baseline || item.align == FlexAlign::last_baseline)) {
    // A definite cross size skips layout above, but §8.5 needs the current line's baseline.
    const auto* flex = dynamic_cast<const FlexElement*>(grid_detail::unwrap(item.node));
    if (c.preferred && flex && flex->css_style() &&
        (flex->css_style()->writing_mode != FlexWritingMode::horizontal_tb) == cross.horizontal) {
      probe.constraints.min_size = probe.constraints.max_size = physical(main, item.main_size, item.cross_size);
      child_percentage_basis(probe, item, ctx);
      if (ctx.placement && !item.props.collapsed) ctx.placement->restore(probe); // Reused by place_line.
      layout_descendant(*item.node, probe, {}, current_block(ctx));
      item.baseline_measured = true;
    }
    align_baseline(item, ctx);
  }
}

} // namespace

void size_line(std::span<Item> items, Line& line, const Context& ctx) {
  const auto line_items = items.subspan(line.begin, line.end - line.begin);
  if (line_items.empty()) return;
  std::vector<LengthItem> lengths;
  lengths.reserve(line_items.size());
  for (const auto& item : line_items) lengths.push_back(item.lengths);
  const float gaps = ctx.gap * static_cast<float>(lengths.size() - 1);
  const auto targets = resolve_lengths(lengths, extent(ctx.content, ctx.axes.main) - gaps);
  float first_after = -indefinite, last_before = -indefinite;
  for (std::size_t i = 0; i < line_items.size(); ++i) {
    auto& item = line_items[i];
    item.main_size = targets[i] + item.main.inset;
    remeasure(item, ctx);
    const auto& margins = item.cross.margin;
    line.cross = std::max(line.cross, item.cross_size + margins.sum());
    if (margins.auto_before || margins.auto_after) continue;
    const float before = margins.before + item.baseline;
    const float after = margins.after + item.cross_size - item.baseline;
    if (item.align != FlexAlign::baseline && item.align != FlexAlign::last_baseline) continue;
    if (!item.last_group) {
      line.first = first_after == -indefinite ? before : std::max(line.first, before);
      first_after = std::max(first_after, after);
    } else {
      line.last = last_before == -indefinite ? after : std::max(line.last, after);
      last_before = std::max(last_before, before);
    }
  }
  line.first_span = std::max(0.f, line.first + first_after);
  line.last_span = std::max(0.f, last_before + line.last);
  line.cross = std::max({line.cross, line.first_span, line.last_span});
}

} // namespace cgpui::flex_detail

#include "element_flex_alignment_internal.hpp"
#include "element_flex_block_internal.hpp"
#include "element_flex_observer_internal.hpp"
#include "cgpui/ui/grid_position_offsets.hpp"

#include <algorithm>

namespace cgpui::flex_detail {
namespace {

void place_line(const FlexElement& root, std::span<Item> items, const Line& line, float line_start,
                const Context& ctx, LayoutObserver* observer) {
  if (items.empty() && !observer) return;
  const auto [main, cross] = ctx.axes;
  const float length = extent(ctx.content, main);
  float room = items.empty() ? length : length - ctx.gap * static_cast<float>(items.size() - 1);
  int count = 0;
  for (const auto& item : items) {
    const auto& m = item.main.margin;
    count += m.auto_before + m.auto_after;
    room -= item.main_size + m.sum();
  }
  const float share = count > 0 ? std::max(0.f, room) / count : 0;
  const auto dist = content_distribution(root, ctx.style.justify_content, room - share * count,
                                         items.size(), main, ctx.style.safe_justify);
  if (observer) {
    const float v = cross.reversed ? extent(ctx.content, cross) - line_start - line.cross : line_start;
    const auto p = physical(main, 0, v);
    observer->line(root, {{ctx.origin.x + p.width, ctx.origin.y + p.height}, physical(main, length, line.cross)},
                   room, share, ctx.gap + dist.between);
  }
  double cursor = dist.start;
  for (auto& item : items) {
    const auto& m = item.main.margin;
    const float from = main.inline_axis ? line_start : static_cast<float>(cursor);
    cursor += m.before + (m.auto_before ? share : 0);
    const auto border_start = static_cast<float>(cursor);
    // §9.4: refit against the final line without changing the column's hypothetical main size.
    const auto& c = item.cross;
    const bool refit = cross.inline_axis && ctx.style.wrap != FlexWrap::nowrap && !item.ratio &&
                       (item.auto_cross || c.keyword == GridItemSizing::fit_content);
    if (const auto* block = refit ? plain_block(item.node) : nullptr) {
      const auto fit = block_content(*block, cross, item.main_size - item.main.inset, ctx.input);
      if (fit.inline_axis) {
        const float available = line.cross - c.inset - c.margin.sum();
        const float used = std::clamp(available, fit.minimum, std::max(fit.minimum, fit.maximum));
        item.cross_size = std::clamp(used, c.low, c.high) + c.inset;
      }
    }
    const float v = line_start + cross_position(item, line, cross);
    const auto pos = physical(main, static_cast<float>(main.reversed ? length - cursor - item.main_size : cursor),
                              cross.reversed ? extent(ctx.content, cross) - v - item.cross_size : v);
    const auto size = physical(main, item.main_size, item.cross_size);
    auto final_input = ctx.input;
    final_input.constraints = {size, size};
    child_percentage_basis(final_input, item, ctx);
    const auto x = main.horizontal ? main : cross, y = main.horizontal ? cross : main;
    const auto shift = grid_relative_offset(*item.node, ctx.content, x.reversed != x.flow_reversed,
                                            y.reversed != y.flow_reversed);
    const Point here{ctx.origin.x + pos.width + shift.x, ctx.origin.y + pos.height + shift.y};
    // Reuse fixed-size baseline layout unless absolute descendants need the actual origin.
    if ((!item.baseline_measured || ctx.positioned_area) && !place_block(item, final_input, ctx, here))
      layout_descendant(*item.node, final_input, here, current_block(ctx));
    item.node->place_layout({here, size});
    if (observer) observer->item(root, {here, size}, item.props.order, m.auto_before ? share : m.before,
                                 m.auto_after ? share : m.after, m.auto_before, m.auto_after);
    cursor += static_cast<double>(item.main_size) + m.after + (m.auto_after ? share : 0);
    if (ctx.fragments) {
      // §10: a row shares one break edge, regardless of item alignment.
      const float to = main.inline_axis ? line_start + line.cross : static_cast<float>(cursor);
      const float edge = main.inline_axis ? v : border_start;
      const auto block = main.inline_axis ? cross : main;
      const float border = block.flow_reversed ? extent(ctx.content, block) - edge - extent(size, block) : edge;
      const auto& margins = main.inline_axis ? c.margin : m;
      // A fragmentainer can advance against this container's logical block direction.
      const auto margin = [&](bool before) {
        if (!(before ? margins.auto_before : margins.auto_after)) return before ? margins.before : margins.after;
        if (!main.inline_axis) return share;
        return std::max(0.f, before ? v-line_start : line_start+line.cross-v-item.cross_size);
      };
      ctx.fragments->items.push_back({from, to, &item == items.data(), item.node->grid_placement().breaks,
                                      item.node, border, border+extent(size, block),
                                      margin(!block.flow_reversed), margin(block.flow_reversed)});
    }
    cursor += ctx.gap + dist.between;
  }
}
} // namespace

void place_lines(const FlexElement& root, std::span<Item> items, std::span<Line> lines, const Context& ctx) {
  const auto [main, cross] = ctx.axes;
  auto* observer = ctx.input.flex_observer;
  if (observer && !observer->begin(root, {ctx.origin, ctx.content}, main.horizontal, main.reversed,
                                   cross.reversed, ctx.gap, ctx.line_gap, lines.size(), items.size()))
    observer = nullptr;
  if (lines.empty()) return;
  const auto align = ctx.style.align_content;
  const float size = extent(ctx.content, cross);
  if (ctx.style.wrap == FlexWrap::nowrap) lines.front().cross = size;
  float remaining = size - ctx.line_gap * static_cast<float>(lines.size() - 1);
  for (const auto& line : lines) remaining -= line.cross;
  if ((align == FlexAlign::stretch || align == FlexAlign::normal) && remaining > 0) {
    for (auto& line : lines) line.cross += remaining / static_cast<float>(lines.size());
    remaining = 0;
  }
  const auto dist = content_distribution(root, align, remaining, lines.size(), cross, ctx.style.safe_content);
  double cursor = dist.start;
  for (const auto& line : lines) {
    place_line(root, items.subspan(line.begin, line.end - line.begin), line, static_cast<float>(cursor), ctx, observer);
    cursor += static_cast<double>(line.cross) + ctx.line_gap + dist.between;
  }
}

} // namespace cgpui::flex_detail

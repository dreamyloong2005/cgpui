#include "element_flex_block_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>

namespace cgpui {

std::optional<float> FlexElement::block_baseline(bool last) const {
  const auto value = block_baselines_[last];
  if (!value || !css_) return value;
  const bool vertical = css_->writing_mode != FlexWritingMode::horizontal_tb;
  const auto& p = grid_placement();
  const bool scrollable = (vertical ? p.scrollable_x : p.scrollable_y).value_or(false);
  // CSS Box Alignment: a baseline outside a scroll container is clamped
  // to the nearest border edge, using its initial scroll position.
  const auto rect = grid_detail::FlexBox::border(*this);
  if (!rect || (!scrollable && box_style().overflow != Overflow::hidden)) return value;
  return std::clamp(*value, 0.f, vertical ? rect->size.width : rect->size.height);
}

namespace flex_detail {
namespace {

bool central(const Context& ctx) {
  return !ctx.style.sideways_text && (ctx.style.writing_mode == FlexWritingMode::vertical_rl ||
                                     ctx.style.writing_mode == FlexWritingMode::vertical_lr);
}

float baseline(const Item& item, const Context& ctx, Axis axis, bool last, bool probe = false) {
  const auto* e = grid_detail::unwrap(item.node);
  const bool sideways = item.node->grid_placement().text_orientation == GridTextOrientation::sideways;
  const bool x = axis.horizontal;
  const auto box = physical(ctx.axes.main, item.main_size, item.cross_size);
  const auto* s = grid_detail::box_style(e);
  const auto margins = s ? s->margin : EdgeSizes{};
  const Size outer{box.width + margins.left + margins.right, box.height + margins.top + margins.bottom};
  const auto scale = ctx.input.scale;
  std::optional<float> value;
  if (auto* custom = dynamic_cast<const GridIntrinsicMeasurement*>(e))
    value = custom->grid_baseline(outer, scale, last, x);
  if (!value && !x) value = grid_detail::text_baseline(e, outer, scale, last);
  if (value) return *value - (x ? margins.left : margins.top);
  if (const auto* flex = dynamic_cast<const FlexElement*>(e); flex && flex->css_style()) {
    const bool vertical = flex->css_style()->writing_mode != FlexWritingMode::horizontal_tb;
    if (vertical == x && flex->block_baseline(last)) return *flex->block_baseline(last);
  }
  if (const auto* grid = dynamic_cast<const GridElement*>(e)) {
    const bool vertical = grid->grid_template().writing_mode != GridWritingMode::horizontal_tb;
    if (vertical == x && grid->block_baseline(last))
      return *grid->block_baseline(last) - (x ? margins.left : margins.top);
  }
  // A stretched block exports its line box, not the stretched bottom.
  if (const auto* block = plain_block(e); block && !block->children().empty()) {
    const auto& children = block->children();
    const auto& child = last ? children.back() : children.front();
    if (auto* text = dynamic_cast<const GridIntrinsicMeasurement*>(child.get())) {
      const auto* inner = grid_detail::box_style(child.get());
      if (inner && s) {
        const auto available = physical(axis, extent(box, axis) - item.cross.inset, item.main_size);
        const auto child_size = child->layout_bounds().value_or(Rect{}).size;
        if (auto b = text->grid_baseline(child_size, scale, last, x)) {
          const auto& p = item.node->grid_placement();
          const bool rl = x && p.writing_mode && grid_block_reversed(*p.writing_mode);
          float start = x ? s->padding.left + s->border_width.left : s->padding.top + s->border_width.top;
          if (rl) start += available.width - child_size.width;
          const float pos = start + *b;
          if ((x ? p.scrollable_x : p.scrollable_y).value_or(false))
            return std::clamp(pos, 0.f, extent(box, axis));
          return pos;
        }
      }
    }
    if (auto b = atomic_baseline(item, ctx, axis, last, probe)) return *b;
  }
  if (central(ctx) && !sideways) return extent(box, axis) / 2;
  return x ? 0.f : box.height;
}

} // namespace

void align_baseline(Item& item, const Context& ctx) {
  const auto a = ctx.axes.cross;
  const auto last = item.align == FlexAlign::last_baseline;
  const auto& p = item.node->grid_placement();
  const bool vertical = p.writing_mode && *p.writing_mode != GridWritingMode::horizontal_tb;
  // Opposing block directions share first with last, not first with first.
  const bool reversed = a.reversed != a.flow_reversed;
  const bool opposite = a.horizontal ? vertical && item.self_reversed != reversed
                                     : a.inline_axis && reversed;
  item.last_group = last != opposite;
  const auto distance = baseline(item, ctx, a, last, true);
  item.baseline = a.reversed ? item.cross_size - distance : distance;
}

// CSS Flexbox §8.5. In logical order, prefer a baseline-sharing item on
// the relevant line. Use the edge item if there is no sharing group.
Baselines export_baselines(std::span<const Item> items, std::span<const Line> lines,
                           const Context& ctx) {
  Baselines result;
  if (lines.empty() || items.empty()) return result;
  const auto [main, cross] = ctx.axes;
  const auto block = main.inline_axis ? cross : main;
  for (bool last : {false, true}) {
    const auto& line = last != cross.flow_reversed ? lines.back() : lines.front();
    auto range = items.subspan(line.begin, line.end - line.begin);
    if (range.empty()) continue;
    auto* selected = last != main.flow_reversed ? &range.back() : &range.front();
    bool use_last = last;
    if (main.inline_axis) {
      for (const auto& item : range) {
        if (item.cross.margin.auto_before || item.cross.margin.auto_after) continue;
        if (item.align != FlexAlign::baseline && item.align != FlexAlign::last_baseline) continue;
        selected = &item;
        use_last = item.align == FlexAlign::last_baseline;
        if (item.last_group == last) break;
      }
    }
    if (auto rect = selected->node->layout_bounds())
      result[last] = (block.horizontal ? rect->origin.x : rect->origin.y) +
                     baseline(*selected, ctx, block, use_last);
  }
  return result;
}

} // namespace flex_detail
} // namespace cgpui

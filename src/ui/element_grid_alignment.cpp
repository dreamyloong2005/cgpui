#include "element_grid_layout_internal.hpp"
#include "element_grid_break_propagation_internal.hpp"
#include "element_grid_flow_internal.hpp"
#include "element_grid_position_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_subgrid_internal.hpp"
#include <algorithm>
namespace cgpui::grid_detail {

GridAlign logical_alignment(GridAlign value, const GridTemplate& t,
                            const SubjectStyle& p, bool columns, bool reverse_flow) {
  using A = GridAlign;
  if (value == A::safe_normal) return A::normal;
  value = flow_alignment(value, reverse_flow);
  const bool self_start = value == A::self_start || value == A::safe_self_start;
  if (self_start || value == A::self_end || value == A::safe_self_end) {
    // Compare physical start edges, including orthogonal writing modes.
    const bool x = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
    const auto mode = p.writing_mode.value_or(t.writing_mode);
    const bool reverse = x == (mode == GridWritingMode::horizontal_tb)
        ? grid_inline_reversed(mode, p.text_orientation.value_or(t.text_orientation), p.rtl.value_or(t.rtl))
        : grid_block_reversed(mode);
    const bool outer = t.axis_reversed(columns);
    const bool safe = value == A::safe_self_start || value == A::safe_self_end;
    if (self_start == (outer == reverse)) return safe ? A::safe_start : A::start;
    return safe ? A::safe_end : A::end;
  }
  const bool left = value == A::left || value == A::safe_left;
  if (!left && value != A::right && value != A::safe_right) return value;
  const bool safe = value == A::safe_left || value == A::safe_right;
  if (left != t.used_rtl()) return safe ? A::safe_start : A::start;
  return safe ? A::safe_end : A::end;
}

float offset(GridAlign align, float extra, std::optional<float> shift) {
  switch (align) {
    case GridAlign::end: return extra;
    case GridAlign::center: return extra / 2;
    case GridAlign::safe_end: return std::max(0.0F, extra);
    case GridAlign::safe_center: return std::max(0.0F, extra / 2);
    // In-flow singleton fallbacks have already resolved to safe
    // positional alignment in the subject's own writing mode.
    case GridAlign::baseline: return shift.value_or(0);
    case GridAlign::last_baseline: return shift ? extra - *shift : positive(extra);
    default: return 0;
  }
}

Rect Layout::cell(const Item& item) const {
  Rect r{{static_cast<float>(columns_.offsets[item.columns.start]),
          static_cast<float>(rows_.offsets[item.rows.start])},
         {columns_.length(item.columns), rows_.length(item.rows)}};
  if (t_.axis_reversed(true)) {
    const float extent = horizontal_ ? box_.content.width : box_.content.height;
    r.origin.x = extent - r.origin.x - r.size.width;
  }
  if (!horizontal_) {
    std::swap(r.origin.x, r.origin.y);
    std::swap(r.size.width, r.size.height);
    if (t_.axis_reversed(false)) {
      r.origin.x = box_.content.width - r.origin.x - r.size.width;
    }
  }
  r.origin.x += box_.content_offset.x;
  r.origin.y += box_.content_offset.y;
  return r;
}

void Layout::finish(Item& item) {
  const Rect area = cell(item);
  resolve_item_edges(*item.element, columns_.length(item.columns), t_.automatic_minimum);
  const bool rx = t_.axis_reversed(horizontal_), ry = t_.axis_reversed(!horizontal_);
  if (t_.automatic_minimum) fit_signed_margins(*item.element, area.size, rx, ry);
  LayoutInput input = input_;
  auto parent = parent_for(item);
  apply_baseline_padding(*item.element, area.size, parent);
  input.parent_tracks = &parent;
  const auto x = alignment(t_, *item.element, horizontal_);
  const auto y = alignment(t_, *item.element, !horizontal_);
  for (bool width : {false, true}) {
    const auto a = width ? x : y;
    if ((a == GridAlign::baseline || a == GridAlign::last_baseline) &&
        !baseline_root_[width]->shifts_[width].contains(item.element)) {
      parent.baseline_fallback[width] = true;
      item.reusable_height = false;
    }
  }
  const bool fill_x = stretches(x, item.element, true), fill_y = stretches(y, item.element, false);
  input.constraints = {.min_size = {fill_x ? area.size.width : 0, fill_y ? area.size.height : 0},
                       .max_size = area.size};
  const bool probed = t_.automatic_minimum && !(horizontal_ && measured_transfer(item, parent.owner, area.size)) &&
                      fit_css_item(input, *item.element, fill_x, fill_y, {}, nullptr, &parent);
  const BreakCapture breaks(capture_, parent, flow_);
  constrain_shared_axes(parent, input.constraints, area.size);
  // A keyword probe can overwrite descendant bounds without changing the measured outer size.
  const bool reuse = !probed && !parent.snapshot && !parent.wrappers && item.reusable_height &&
      SubjectStyle(*item.element).content_baseline == GridContentBaseline::none &&
      ((fill_x && fill_y) || parent.owner) &&
      item.measured.width == area.size.width && item.measured.height == area.size.height &&
      item.measured.width >= input.constraints.min_size.width &&
      item.measured.height >= input.constraints.min_size.height &&
      item.measured.width <= input.constraints.max_size.width &&
      item.measured.height <= input.constraints.max_size.height;
  const auto size = reuse ? item.measured : layout_bound_item(item, parent, input);
  if (capture_) capture_breaks(*capture_, item, parent.wrappers);
  breaks.propagate();
  const float dx = area.size.width - size.width, dy = area.size.height - size.height;
  float left = aligned_offset(*item.element, true, x, dx);
  float top = aligned_offset(*item.element, false, y, dy);
  if (rx) left = dx - left;
  if (ry) top = dy - top;
  const auto& m = item.element->grid_placement().auto_margins;
  if (dx > 0 && (m.left || m.right)) left = m.left ? dx / (m.right ? 2 : 1) : 0;
  if (dy > 0 && (m.top || m.bottom)) top = m.top ? dy / (m.bottom ? 2 : 1) : 0;
  item.flow_block_origin = horizontal_ ? area.origin.y + top : area.origin.x + left;
  item.flow_inline_origin = horizontal_ ? area.origin.x + left : area.origin.y + top;
  if (!in_flow_extent_) in_flow_extent_ = scroll_size(true);
  include_flow_box(*in_flow_extent_, {{area.origin.x + left, area.origin.y + top}, size},
                   {box_.content_offset, box_.content}, root_.style().padding, rx, ry);
  const auto& sticky = item.element->grid_placement().sticky;
  const Point shift = sticky ? Point{} : grid_relative_offset(*item.element, area.size, rx, ry);
  if (flow_) breaks.record(item, area.size, {rx ? dx - left : left, ry ? dy - top : top},
                          {rx ? -shift.x : shift.x, ry ? -shift.y : shift.y});
  Rect box{{area.origin.x + (left + shift.x), area.origin.y + (top + shift.y)}, size};
  if (sticky) box.origin = sticky_origin(*item.element, *sticky, box, {box_.content_offset, box_.content}, rx, ry);
  item.element->place_layout(box);
}
} // namespace cgpui::grid_detail

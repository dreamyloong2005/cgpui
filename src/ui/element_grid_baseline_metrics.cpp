#include "element_grid_limits_internal.hpp"
#include "element_grid_baseline_limits_internal.hpp"
#include "element_grid_content_baseline_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

static std::optional<float> fixed_space(const Axis& axis, Range range) {
  // A Grid Lanes item is measured before its candidate tracks are known.
  if (!range.definite()) return {};
  float space = (range.span - 1) * axis.gap;
  for (int i = range.start; i < range.end(); ++i) {
    const auto& s = axis.sizing[i];
    if (s.minimum != GridTrack::Kind::pixels || s.maximum != GridTrack::Kind::pixels ||
        s.base != s.limit) return {};
    space += s.base;
  }
  return space;
}

float Layout::aligned_offset(const Element& item, bool width, GridAlign align, float extra) const {
  using A = GridAlign;
  if (align != A::baseline && align != A::last_baseline) return offset(align, extra, {});
  if (const auto shift = baseline_shift(&item, width)) return offset(align, extra, shift);
  // CSS Align §4.2: with no peer, recover the subject's authored
  // preference. The compatible mode used to synthesize its baseline
  // does not determine self-start / self-end (CSSWG #13539).
  const SubjectStyle placement(item);
  const bool columns = width == horizontal_;
  const bool last = (align == A::last_baseline) != reversed_baseline(t_, placement, columns);
  const auto fallback = last ? A::safe_self_end : A::safe_self_start;
  return offset(logical_alignment(fallback, t_, placement, columns), extra, {});
}

void Layout::record_baseline(Contribution& c, const Element& element, bool width) const {
  const bool columns = horizontal_ == width;
  const auto self = alignment(t_, element, columns);
  const auto content = content_group(t_, element, columns);
  const auto align = content.value_or(self);
  const auto& p = element.grid_placement();
  const auto& m = p.auto_margins;
  const bool automatic = width ? m.left || m.right : m.top || m.bottom;
  if (align != GridAlign::baseline && align != GridAlign::last_baseline) return;
  if (automatic && !content) return;
  const auto* e = unwrap(&element);
  const auto* s = box_style(e);
  const bool percent = s && percentage_item_size(p, *s, width);
  c.last_baseline = align == GridAlign::last_baseline;
  c.content_edge = content.has_value();
  c.conditional_edge = c.content_edge && c.last_baseline && (automatic || self == GridAlign::safe_end);
  const SubjectStyle subject(element);
  const bool last = c.last_baseline != reversed_baseline(t_, subject, columns);
  // Grid §§11.3–4 test the item's size, not the baseline distance:
  // even a constant first line cannot participate in a sizing cycle.
  const auto& context = *baseline_root_[width];
  if (c.range.definite() && !context.t_.lanes &&
      (percent || percentage_baseline_limits(p, width))) {
    c.participant = &element;
    c.local_last = last;
    c.baseline_inset = 0;
    return;
  }
  const auto space = fixed_space(columns ? columns_ : rows_, c.range);
  const bool inline_axis = width == (subject.writing_mode.value_or(t_.writing_mode) ==
                                      GridWritingMode::horizontal_tb);
  float extent = c.max_content;
  if (percent && space) {
    LayoutConstraints limits;
    (width ? limits.max_size.width : limits.max_size.height) = *space;
    constrain_css_item(limits, element);
    extent = width ? limits.max_size.width : limits.max_size.height;
  } else if (inline_axis && space) {
    extent = std::clamp(*space, c.min_content, c.max_content);
  }

  Size size = element.layout_bounds().value_or(Rect{}).size;
  (width ? size.width : size.height) = extent;
  // Projected items use the shared track owner's dominant baseline (§9).
  const auto b = context.item_baseline(e, size, last, width);
  if (percent && !space && (!b || last || inline_axis || dynamic_cast<const GridElement*>(e))) return;

  const bool far_side = c.last_baseline != t_.axis_reversed(columns);
  if (!b && inline_axis && !space && c.min_content < c.max_content) {
    // Intrinsic sizing must not assume an unwrapped orthogonal line when
    // the baseline is itself a function of the available inline size.
    c.synthetic_extent = c.max_content;
    extent = c.min_content;
    if (!columns && width == far_side) c.max_content = extent;
  }
  (width ? size.width : size.height) = extent;
  const float physical = b ? *b : context.synthesize_baseline(e, size, width);
  c.participant = &element;
  c.baseline_extent = extent;
  c.baseline_distance = far_side ? extent - physical : physical;
}

} // namespace cgpui::grid_detail

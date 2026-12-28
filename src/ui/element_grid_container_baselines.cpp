#include "element_grid_layout_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "element_grid_content_baseline_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <typeinfo>

std::optional<float> cgpui::GridElement::block_baseline(bool last) const {
  return block_baselines_[last];
}

namespace cgpui::grid_detail {

// CSS Align §9.1: in the initial scroll position, clamp a scroll
// container's baseline to its border, not to its margin or content.
float scroll_baseline(const Element& e, const Style* box, Size size, bool width,
                      float baseline, bool port) {
  if (!port && !scrollable(e, box, width)) return baseline;
  const auto m = box ? box->margin : EdgeSizes{};
  const float low = width ? m.left : m.top;
  const float high = width ? size.width - m.right : size.height - m.bottom;
  return std::clamp(baseline, low, std::max(low, high));
}

std::optional<float> Layout::item_baseline(const Element* e, Size size, bool last,
                                           bool width) const {
  if (const auto* grid = dynamic_cast<const GridElement*>(e)) {
    const bool vertical = grid->grid_template().writing_mode != GridWritingMode::horizontal_tb;
    if (vertical == width) return grid->block_baseline(last);
  }
  if (const auto* flex = dynamic_cast<const FlexElement*>(e); flex && flex->css_style()) {
    const bool vertical = flex->css_style()->writing_mode != FlexWritingMode::horizontal_tb;
    if (vertical == width) {
      auto line = flex->block_baseline(last);
      if (const auto* box = FlexBox::used(flex); line && box)
        *line += width ? box->margin.left : box->margin.top;
      return line;
    }
  }
  std::optional<float> line;
  if (const auto* custom = dynamic_cast<const GridIntrinsicMeasurement*>(e)) {
    // CSS Align §9.3 and CSS Inline §4.1: the Grid establishes the
    // dominant baseline. The requested physical axis selects the
    // baseline set of each subject, not the context's writing mode.
    const auto kind = !grid_vertical_typography(t_.writing_mode) || t_.text_orientation == GridTextOrientation::sideways
                          ? GridBaselineKind::alphabetic : GridBaselineKind::central;
    line = custom->grid_alignment_baseline(size, input_.scale, last, width, kind);
  } else if (e && typeid(*e) == typeid(StyledElement)) {
    // Align §9.1: only a contributing in-flow child supplies the line.
    // Synthesizing at an empty sibling would hide later natural lines.
    const auto& block = static_cast<const StyledElement&>(*e);
    const auto& p = e->grid_placement();
    const auto mode = p.writing_mode.value_or(t_.writing_mode);
    if (width == (mode == GridWritingMode::horizontal_tb)) return {};
    if (last && scrollable(block, &block.style(), width)) {
      // Legacy baseline-source:auto uses the block-end margin edge.
      line = width ? (grid_block_reversed(mode) ? 0 : size.width) : size.height;
    } else if (const auto outer = block.layout_bounds()) {
      const auto& children = block.children();
      for (std::size_t i = 0; i < children.size() && !line; ++i) {
        const auto& child = children[last ? children.size() - i - 1 : i];
        if (!child || child->position() != Position::relative) continue;
        const auto rect = child->layout_bounds();
        if (!rect) continue;
        // CSS 2 §10.8.1: a horizontal inline-block contributes its last
        // line, or its bottom margin edge when it has no usable line.
        const bool atomic = !width && child->flex_item().inline_block;
        line = item_baseline(unwrap(child.get()), rect->size, atomic || last, width);
        if (atomic && (!line || overflow_axes(*child, box_style(child.get())).clips())) line = rect->size.height;
        if (line) *line += width ? rect->origin.x - outer->origin.x : rect->origin.y - outer->origin.y;
      }
    }
  } else if (!width) line = text_baseline(e, size, input_.scale, last);
  if (line) return scroll_baseline(*e, box_style(e), size, width, *line, false);
  return {};
}

float Layout::synthesize_baseline(const Element* e, Size size, bool width) const {
  const auto* style = box_style(e);
  const auto m = style ? style->margin : EdgeSizes{};
  // Vertical mixed/upright text uses the central baseline in either
  // alignment axis. Sideways text uses the alphabetic (under) edge.
  if (grid_vertical_typography(t_.writing_mode) && t_.text_orientation != GridTextOrientation::sideways) {
    return width ? (size.width + m.left - m.right) / 2 : (size.height + m.top - m.bottom) / 2;
  }
  if (!width) return size.height - m.bottom;
  // CSS Align §9.1: a horizontal item synthesizes its X baseline in
  // the vertical row's writing mode. An already-vertical item retains
  // its line orientation. Only sideways-lr has line-under on the right.
  const auto item = e ? SubjectStyle(*e).writing_mode.value_or(t_.writing_mode) : t_.writing_mode;
  const auto mode = item == GridWritingMode::horizontal_tb ? t_.writing_mode : item;
  return mode == GridWritingMode::sideways_lr ? size.width - m.right : m.left;
}

} // namespace cgpui::grid_detail

#include "element_grid_subject_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_ratio_internal.hpp"

namespace cgpui::grid_detail {

SubjectStyle::SubjectStyle(const GridPlacement& p)
    : writing_mode(p.writing_mode), text_orientation(p.text_orientation),
      rtl(p.rtl), content_baseline(p.content_baseline) {}

// An inner Grid is also a Grid item. Its own computed values apply
// without repeating the container declaration on its outer placement.
// Never cache these on the element: set_grid_template can change them.
SubjectStyle::SubjectStyle(const Element& e) : SubjectStyle(e.grid_placement()) {
  const auto* node = unwrap(&e);
  const auto* grid = dynamic_cast<const GridElement*>(node);
  if (!grid) {
    merge_flex(node);
    return;
  }
  const auto& t = grid->grid_template();
  if (!writing_mode) writing_mode = t.writing_mode;
  if (!text_orientation) text_orientation = t.text_orientation;
  if (!rtl) rtl = t.rtl;
  if (content_baseline != GridContentBaseline::none) return;
  if (t.align_content == GridDistribution::baseline) content_baseline = GridContentBaseline::first;
  if (t.align_content == GridDistribution::last_baseline) content_baseline = GridContentBaseline::last;
}

GridPlacement lane_placement(const Element& child) {
  const SubjectStyle subject(child);
  auto p = child.grid_placement();
  p.writing_mode = subject.writing_mode;
  p.text_orientation = subject.text_orientation;
  p.rtl = subject.rtl;
  p.content_baseline = subject.content_baseline;
  return p;
}

// Align §§9.1–2: use a natural block flow when available. For
// synthesis a row supplies its mode, but a column runs parallel to
// the Grid's block flow (CSSWG #7775). A vertical item then assumes
// horizontal-tb; a horizontal item assumes vertical-lr or vertical-rl
// based on its own direction, not the Grid's inline progression.
bool reversed_baseline(const GridTemplate& t, const SubjectStyle& p, bool columns) {
  const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto mode = p.writing_mode.value_or(t.writing_mode);
  if (width != (mode == GridWritingMode::horizontal_tb))
    return t.axis_reversed(columns) != grid_block_reversed(mode);
  if (!columns) return false;
  return t.axis_reversed(true) != (width && p.rtl.value_or(t.rtl));
}

GridAlign alignment(const GridTemplate& t, const Element& e, bool columns) {
  const auto& p = e.grid_placement();
  const auto own = columns ? p.justify_self : p.align_self;
  const auto value = own == GridAlign::automatic
      ? (columns ? t.justify_items : t.align_items) : own;
  if ((value == GridAlign::normal || value == GridAlign::safe_normal) && p.aspect_ratio)
    return ratio_alignment(t, e, columns);
  if (value == GridAlign::baseline || value == GridAlign::last_baseline) {
    if (!reversed_baseline(t, e, columns)) return value;
    return value == GridAlign::baseline ? GridAlign::last_baseline : GridAlign::baseline;
  }
  return logical_alignment(value, t, e, columns);
}

} // namespace cgpui::grid_detail

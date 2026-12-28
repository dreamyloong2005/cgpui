#include "element_grid_subject_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace cgpui::grid_detail {
namespace {

GridWritingMode subject_mode(FlexWritingMode mode) {
  using W = FlexWritingMode;
  switch (mode) {
    case W::vertical_rl: return GridWritingMode::vertical_rl;
    case W::vertical_lr: return GridWritingMode::vertical_lr;
    case W::sideways_rl: return GridWritingMode::sideways_rl;
    case W::sideways_lr: return GridWritingMode::sideways_lr;
    default: return GridWritingMode::horizontal_tb;
  }
}

} // namespace

// Align §4.1: reversing a flex line doesn't change the box's own start.
void SubjectStyle::merge_flex(const Element* element) {
  const auto* flex = dynamic_cast<const FlexElement*>(element);
  if (!flex) return;
  const auto* style = flex->css_style();
  if (!style) {
    content_baseline = GridContentBaseline::none;
    return;
  }
  if (!writing_mode) writing_mode = subject_mode(style->writing_mode);
  if (!rtl) rtl = style->rtl;
  if (!text_orientation) {
    text_orientation = style->upright ? GridTextOrientation::upright :
        style->sideways_text ? GridTextOrientation::sideways : GridTextOrientation::mixed;
  }
  // Align §5.4 excludes column flexboxes: the cross axis isn't the block axis.
  if (style->direction == FlexFlow::column || style->direction == FlexFlow::column_reverse)
    content_baseline = GridContentBaseline::none;
  else if (content_baseline == GridContentBaseline::none) {
    if (style->align_content == FlexAlign::baseline) content_baseline = GridContentBaseline::first;
    if (style->align_content == FlexAlign::last_baseline) content_baseline = GridContentBaseline::last;
  }
}

} // namespace cgpui::grid_detail

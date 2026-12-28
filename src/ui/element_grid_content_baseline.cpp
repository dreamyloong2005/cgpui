#include "element_grid_content_baseline_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace cgpui::grid_detail {

// CSS Align §5.4: content and self baselines share a group, but only
// coordinated non-replaced boxes take the shim inside their border.
std::optional<GridAlign> content_group(const GridTemplate& t, const Element& e, bool columns) {
  using A = GridAlign;
  const SubjectStyle p(e);
  if (p.content_baseline == GridContentBaseline::none) return {};
  const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto mode = p.writing_mode.value_or(t.writing_mode);
  if (width == (mode == GridWritingMode::horizontal_tb)) return {};
  const auto* box = unwrap(&e);
  if (!dynamic_cast<const StyledElement*>(box) && !dynamic_cast<const FlexElement*>(box)) return {};
  const bool last = p.content_baseline == GridContentBaseline::last;
  const bool end = last != reversed_baseline(t, p, columns);
  const auto m = e.grid_placement().auto_margins;
  const bool low = width ? m.left : m.top;
  const bool high = width ? m.right : m.bottom;
  if (low || high) {
    const bool far = last != grid_block_reversed(mode);
    if (low == high || low != far) return {};
  } else {
    const auto a = alignment(t, e, columns);
    const bool edge = end ? a == A::end || a == A::safe_end : a == A::start || a == A::safe_start;
    // This tests the alignment preference, not whether sizing actually
    // stretches a particular box. Definite sizes can coordinate too.
    if (!edge && (last || (a != A::stretch && a != A::normal))) return {};
  }
  return end ? A::last_baseline : A::baseline;
}

GridAlign baseline_alignment(const GridTemplate& t, const Element& e, bool columns) {
  if (const auto content = content_group(t, e, columns)) return *content;
  return alignment(t, e, columns);
}

float Layout::apply_baseline_padding(const Element& e, Size area, ParentTracks& parent) const {
  const SubjectStyle p(e);
  if (p.content_baseline == GridContentBaseline::none) return 0;
  const auto mode = p.writing_mode.value_or(t_.writing_mode);
  const bool width = mode != GridWritingMode::horizontal_tb;
  const bool columns = width == horizontal_;
  if (!content_group(t_, e, columns)) return 0;
  const float delta = baseline_shift(&e, width).value_or(0);
  if (!(delta > 0)) return 0;
  const auto* item = unwrap(&e);
  const bool last = p.content_baseline == GridContentBaseline::last;
  const bool far = last != grid_block_reversed(mode);
  // An auto margin can only coordinate the far edge with positive
  // free space. Resolve against the final area, not the whole Grid.
  const auto m = e.grid_placement().auto_margins;
  if (width ? m.left || m.right : m.top || m.bottom) {
    const auto size = item->layout_bounds().value_or(Rect{}).size;
    if (far && (width ? size.width + delta > area.width : size.height + delta > area.height)) return 0;
  }
  // A StyledElement gets a fresh used style from resolve_item_edges.
  // A CSS Flex box resolves its own padding during layout instead.
  const auto* styled = dynamic_cast<const StyledElement*>(item);
  if (styled && !styled->grid_box_) styled->grid_box_ = std::make_unique<Style>(styled->style());
  auto& pad = styled ? styled->grid_box_->padding : parent.flex_baseline_padding;
  if (width) (far ? pad.right : pad.left) += delta;
  else (far ? pad.bottom : pad.top) += delta;
  return delta;
}

} // namespace cgpui::grid_detail

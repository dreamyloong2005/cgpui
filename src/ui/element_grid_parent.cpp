#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

ParentTracks Layout::parent_for(const Item& item) const {
  const auto* subject = unwrap(item.element);
  ParentTracks parent{dynamic_cast<const GridElement*>(subject), &columns_, &rows_,
                      item.columns, item.rows, &spec_, plan_.before_columns, plan_.before_rows, this};
  parent.subject = subject;
  return parent;
}

// Align §4.2: use the original preference in the same physical axis
// before distributing the contents of a self-aligned Grid or Flex box.
// Grid §11.4: cyclic exclusion acts as if the fallback had been specified.
GridAlign distribution_baseline(const ParentTracks* parent, const Element& e, bool width) {
  using A = GridAlign;
  if (!parent || !parent->spec || (parent->subject != &e && parent->owner != &e) ||
      parent->baseline_fallback[width] || e.position() != Position::relative) return A::automatic;
  const auto& p = e.grid_placement();
  const auto m = p.auto_margins;
  if (width ? m.left || m.right : m.top || m.bottom) return A::automatic;
  const bool justify = width == parent->spec->horizontal;
  auto align = justify ? p.justify_self : p.align_self;
  if (align == A::automatic)
    align = justify ? parent->spec->justify_items : parent->spec->align_items;
  return align == A::baseline || align == A::last_baseline ? align : A::automatic;
}

} // namespace cgpui::grid_detail

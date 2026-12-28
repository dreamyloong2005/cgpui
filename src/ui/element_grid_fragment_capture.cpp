#include "element_grid_break_propagation_internal.hpp"
#include "element_grid_block_breaks_internal.hpp"
#include "element_grid_breaks_internal.hpp"
#include "element_grid_fragment_position_internal.hpp"

#include <typeinfo>

namespace cgpui::grid_detail {

void BreakCapture::record(const Item& item, Size size, Point inset, Point shift) const {
  const bool width = flow_->columns == binding_.spec->horizontal;
  const auto mode = item.element->grid_placement().writing_mode.value_or(outer_->writing_mode);
  const auto& axis = flow_->columns ? binding_.spec->columns : binding_.spec->rows;
  if (!width && mode == GridWritingMode::horizontal_tb)
    capture_block_flow(*flow_, *item.element, binding_.wrappers, axis.reversed);
  flow_->items.push_back({item.element, flow_->columns ? item.columns : item.rows,
                          width ? size.width : size.height, width ? inset.x : inset.y,
                          width ? shift.x : shift.y});
}

bool splittable_track(const GridElement& root, std::span<const FragmentItem> items, GridFragmentainer host,
                      std::size_t track, bool growable, bool started) {
  // Try a fresh fragment for the first fixed track. Once the Grid has
  // started, a later fixed track may split without growing. Keep a
  // spanning item's existing cuts at its intermediate row boundaries.
  if (!growable && !track && !started) return false;
  for (const auto& item : items) {
    if (!growable && item.first != track) return false;
    const auto& child = *root.children()[item.index];
    if (typeid(child) != typeid(StyledElement) || child.flex_item().containment.contains_size(false) ||
        avoid_inside(child.grid_placement().breaks, host))
      return false;
  }
  return !items.empty();
}

} // namespace cgpui::grid_detail

#include "element_grid_descendant_image_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <typeinfo>

namespace cgpui::grid_detail {

static bool percent_image(const Element& child) {
  const auto* image = dynamic_cast<const ImageElement*>(unwrap(&child));
  return image && percentage_item_size(child.grid_placement(), image->style_state().base, false);
}

bool has_ratio(const Element& item) {
  if (item.grid_placement().aspect_ratio) return true;
  const auto* e = unwrap(&item);
  if (const auto* image = dynamic_cast<const ImageElement*>(e)) {
    const auto size = image_ratio(*image, {});
    return size.width > 0 && size.height > 0;
  }
  // Grid §12.1: the dependency can be inside the item. A nested Grid
  // instead owns its own sizing pass (or contributes through a subgrid).
  const auto* block = dynamic_cast<const StyledElement*>(e);
  if (!block || dynamic_cast<const GridElement*>(block)) return false;
  return std::ranges::any_of(block->children(), [](const auto& child) {
    return child && child->position() == Position::relative && percent_image(*child);
  });
}

LayoutOutput layout_grid_block_child(const Element& child, LayoutInput input,
                                     const LayoutConstraints& block) {
  const auto* tracks = input.parent_tracks;
  if (tracks && tracks->spec && tracks->spec->columns.automatic_minimum) {
    // A Grid item's minimum constrains its own box, not each child
    // stacked inside it. Keep the available space for percentage sizing.
    input.constraints.min_size = {};
    // This is not a direct Grid item. Refresh its block style here: it
    // never passes through Layout::finish, including after an inline edit.
    const float width = input.constraints.max_size.width;
    Layout::resolve_item_edges(child, std::isfinite(width) ? width : 0, true);
    // A definite block size can overflow its parent, even on an empty
    // leaf. Compute the border box before clipping or propagating it.
    // It also supplies the static rectangle for positioned descendants.
    if (typeid(child) == typeid(StyledElement)) {
      const auto& box = static_cast<const StyledElement&>(child);
      const auto& p = child.grid_placement();
      if (preferred_item_size(p, box.style(), true, width) ||
          preferred_item_size(p, box.style(), false, input.constraints.max_size.height))
        constrain_css_item(input.constraints, child);
    }
  }
  if (tracks && tracks->spec && tracks->spec->columns.automatic_minimum &&
      block.min_size.height == block.max_size.height && std::isfinite(block.max_size.height) &&
      percent_image(child)) {
    // The item has a definite block size. Its content box, not the Grid
    // area, is the percentage basis. The image is not itself stretched,
    // even if the available width is zero; its ratio can cause overflow.
    const auto basis = input.constraints.max_size;
    input.constraints = {};
    constrain_css_item(input.constraints, child, basis);
  }
  return child.layout(input);
}

} // namespace cgpui::grid_detail

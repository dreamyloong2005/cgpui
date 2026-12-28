#include "element_grid_fragment_position_internal.hpp"
#include "element_grid_fragment_projection_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <cmath>

namespace cgpui::grid_detail {

// A peer may already have stretched this item past its last child.
// Only the actual content moves across an internal break (Grid §13).
// The remaining stretch space is a background, not another continuation.
Result<double> slice_stack(const FragmentAxis& axis, const FragmentItem& item, const StyledElement& block,
                           double position, FragmentWriter& writer) {
  const auto& style = block.style();
  if (!item.nested->forced_stack &&
      static_cast<float>(std::fmod(position, axis.page) + item.bounds.size.height) <= axis.page)
    return axis.slice(item, position, writer);
  if (preferred_item_size(block.grid_placement(), style, false, item.size))
    return axis.slice(item, position, writer);
  const auto& children = block.children();
  for (auto it = children.rbegin(); it != children.rend(); ++it) {
    if (!*it || (*it)->position() != Position::relative) continue;
    const auto bounds = (*it)->layout_bounds();
    if (!bounds) break;
    const auto bottom = bounds->origin.y - item.bounds.origin.y + bounds->size.height +
                        style.padding.bottom + style.margin.bottom;
    const auto& layout = item.nested->layout;
    if (!(bottom >= layout.rows.offsets.back() && bottom < item.bounds.size.height)) break;
    FragmentProjection content{layout};
    content.layout.content.size.height = bottom;
    content.layout.rows.sizes.back() = bottom - layout.rows.offsets.back();
    auto source = item;
    source.bounds.size.height = bottom;
    return axis.slice(source, position, writer, &content);
  }
  return axis.slice(item, position, writer);
}

} // namespace cgpui::grid_detail

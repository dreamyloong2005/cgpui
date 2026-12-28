#include "cgpui/ui/grid_container_box.hpp"
#include "element_grid_internal.hpp"

#include <cmath>

namespace cgpui {

Result<Style> grid_container_edges(
    Style original, const GridPlacement& edges, Size containing_block, GridWritingMode containing_mode) {
  const float basis = containing_mode == GridWritingMode::horizontal_tb
      ? containing_block.width : containing_block.height;
  if (!std::isfinite(basis) || basis < 0)
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid containing inline size"});
  grid_detail::resolve_edges(original.margin, edges.margin, {basis, basis}, true);
  grid_detail::resolve_edges(original.padding, edges.padding, {basis, basis}, false);
  return original;
}

} // namespace cgpui

#include "element_flex_cyclic_internal.hpp"

namespace cgpui::flex_detail {
namespace {

bool relative_edges(const GridEdgeSizes& edges) {
  const auto relative = [](const std::optional<GridEdgeLength>& edge) {
    return edge && (edge->percent != 0 || edge->calculation);
  };
  return relative(edges.left) || relative(edges.right) || relative(edges.top) || relative(edges.bottom);
}

} // namespace

void resolve_cyclic_edges(std::span<Item> items, const Context& ctx, float inline_size, bool intrinsic) {
  // CSS Sizing §5.2.2: cyclic margins and padding contribute zero
  // percentages to intrinsic sizing, then use the resulting inline size.
  // Use a separate context for the final inline pass. A forced size
  // marked indefinite by an ancestor does not establish a new basis.
  auto used = ctx;
  const auto main = ctx.axes.main;
  used.definite = physical(main, inline_size, extent(ctx.definite, ctx.axes.cross));
  for (auto& item : items) {
    const auto& placement = item.node->grid_placement();
    if (intrinsic && depends_on_inline_size(item, main.horizontal))
      item = measure(*item.node, used, inline_size);
    else if (relative_edges(placement.margin) || relative_edges(placement.padding))
      item = measure(*item.node, ctx, inline_size);
  }
}

} // namespace cgpui::flex_detail

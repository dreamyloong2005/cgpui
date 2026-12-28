#include "element_flex_root_box_internal.hpp"
#include "element_flex_block_internal.hpp"
#include "element_grid_internal.hpp"
#include "element_grid_flex_box_internal.hpp"

#include <cmath>

namespace cgpui::flex_detail {

// Resolve once for sizing, the content origin and the padding-box
// containing block. Grid content alignment is extra used padding, not
// an authored value that can be overwritten by a percentage declaration.
RootBox root_box(const FlexElement& root, const LayoutInput& input, Axis main, Axis cross) {
  const auto& style = root.box_style();
  const auto limit = input.constraints.max_size;
  const float basis = input.positioned_block ? input.positioned_block->inline_basis
                                             : extent(limit, main.inline_axis ? main : cross);
  const float edge = std::isfinite(basis) ? basis : 0;
  auto padding = style.padding;
  const auto* used = grid_detail::FlexBox::used(&root);
  if (used) padding = used->padding;
  else grid_detail::resolve_edges(padding, root.grid_placement().padding, {edge, edge}, false);
  if (input.parent_tracks && input.parent_tracks->subject == &root) {
    const auto& add = input.parent_tracks->flex_baseline_padding;
    padding.top += add.top;
    padding.right += add.right;
    padding.bottom += add.bottom;
    padding.left += add.left;
  }
  const auto axis = [&](Axis a) {
    auto size = dimension(root, style, a, extent(limit, a), basis, &padding);
    if (used) size.margin = {}; // Already outside the Flex border-box offer.
    return size;
  };
  return {axis(main), axis(cross), padding};
}

} // namespace cgpui::flex_detail

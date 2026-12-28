#include "element_flex_block_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

Size block_ratio(const Element& child, std::optional<float>& width, std::optional<float>& height) {
  const auto& hint = child.grid_placement().aspect_ratio;
  Size ratio;
  const auto* image = dynamic_cast<const ImageElement*>(grid_detail::unwrap(&child));
  if (image && !child.flex_item().svg_no_ratio)
    ratio = grid_detail::image_ratio(*image, hint);
  else if (hint) ratio = {hint->width, hint->height};
  if (ratio.width > 0 && ratio.height > 0) {
    // A viewBox supplies a ratio, not pixel dimensions. With no definite
    // size, contain it in the default replaced-object rectangle.
    if (!width && !height && image && child.flex_item().svg_ratio_only)
      width = std::min(300.f, 150.f * ratio.width / ratio.height);
    if (!width && height) width = *height * ratio.width / ratio.height;
    if (!height && width) height = *width * ratio.height / ratio.width;
  }
  return ratio;
}

float minimum_advance(const Element& child, const Box& box, float width, bool vertical) {
  if (box.min_inline) return *box.min_inline;
  // CSS Sizing §5.2.1: a cyclic percentage on the inline dimension
  // leaves the edge decorations in the min-content contribution.
  if (!child.flex_item().svg_ratio_only) return width;
  const auto* style = grid_detail::box_style(grid_detail::unwrap(&child));
  if (!style) return width;
  const auto& pct = style->percentage_size;
  if (vertical ? pct.height : pct.width)
    return width - (vertical ? box.content.height : box.content.width);
  return width;
}

} // namespace cgpui::flex_detail

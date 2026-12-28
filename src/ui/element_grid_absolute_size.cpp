#include "element_grid_absolute_size_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

namespace cgpui::grid_detail {
namespace {

bool normal(GridAlign align) {
  return align == GridAlign::automatic || align == GridAlign::normal;
}

} // namespace

// A plain empty box needs no intrinsic probe. Resolve percentages against
// the final containing block, while only stretch uses the inset rectangle.
// This does not alter the retained source when a fragment changes size.
std::optional<float> empty_positioned_size(const Element& item, Size area, bool width,
                                           GridAlign align, bool both, float room) {
  const auto& p = item.grid_placement();
  if (typeid(item) != typeid(StyledElement) || p.aspect_ratio || needs_item_keywords(p) ||
      !static_cast<const StyledElement&>(item).children().empty()) return {};
  LayoutConstraints limits;
  auto& used = width ? limits.min_size.width : limits.min_size.height;
  // A definite preferred size overrides this lower bound in constrain_css_item.
  if (both && (normal(align) || stretches(align, &item, width))) used = positive(room);
  constrain_css_item(limits, item, area);
  return used;
}

// Position §4.1: normal stretches a non-replaced automatic size between
// definite insets. Distribute any auto margins *after* sizing the box.
void fit_positioned_item(const Layout& layout, const Element& item, LayoutInput& input,
                         ParentTracks& parent, Size area, GridEdgeFlags insets,
                         GridAlign x, GridAlign y) {
  const auto& p = item.grid_placement();
  const auto* node = unwrap(&item);
  const auto* style = box_style(node);
  const bool ordinary = style && !dynamic_cast<const ImageElement*>(node);
  const bool auto_x = ordinary && p.limits.width_keyword == GridItemSizing::automatic &&
                      !preferred_item_size(p, *style, true, area.width);
  const bool auto_y = ordinary && p.limits.height_keyword == GridItemSizing::automatic &&
                      !preferred_item_size(p, *style, false, area.height);
  const bool both_x = insets.left && insets.right;
  const bool both_y = insets.top && insets.bottom;
  bool fill_x = both_x && ((auto_x && normal(x)) || stretches(x, &item, true));
  bool fill_y = both_y && ((auto_y && normal(y)) || stretches(y, &item, false));
  const bool ratio = p.aspect_ratio && p.aspect_ratio->width > 0 && p.aspect_ratio->height > 0;
  if (ratio && ordinary) {
    // A definite preferred size drives the other axis. With two auto
    // sizes, the sole axis with an auto inset depends on the ratio; if
    // neither axis has an auto inset the block axis depends on it.
    const bool horizontal = p.writing_mode ? *p.writing_mode == GridWritingMode::horizontal_tb
                                          : parent.spec->horizontal;
    if (auto_x && normal(x) && (!auto_y || (both_y && !horizontal))) fill_x = false;
    if (auto_y && normal(y) && (!auto_x || (both_x && horizontal))) fill_y = false;
  }
  if (fill_x) input.constraints.min_size.width = input.constraints.max_size.width;
  if (fill_y) input.constraints.min_size.height = input.constraints.max_size.height;

  // Grid §10: the placed area supplies a percentage basis, not a
  // subgrid span. Pass the fit-content offer into the nested Grid so
  // it retains resolved edges and clamps in its own logical inline axis.
  // A wholly intrinsic ratio still needs the standalone container pass.
  if (FlexBox::used(node) || (parent.owner && (!ratio || fill_x || fill_y || !auto_x || !auto_y)))
    input.parent_tracks = &parent;
  layout.fit_css_item(input, item, fill_x, fill_y, area, nullptr, &parent);
}

} // namespace cgpui::grid_detail

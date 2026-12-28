#include "element_grid_feedback_internal.hpp"

#include "element_flex_axes_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

bool relays_height(const GridTemplate& parent, const Element& item, DpiScale scale) {
  const auto* node = unwrap(&item);
  const auto* grid = dynamic_cast<const GridElement*>(node);
  const auto* flex = dynamic_cast<const FlexElement*>(node);
  if (!grid && (!flex || !flex->css_style())) return false;
  const auto& p = item.grid_placement();
  if (p.aspect_ratio) return false;
  const auto align = alignment(parent, item, parent.writing_mode != GridWritingMode::horizontal_tb);
  const auto& style = grid ? grid->style() : flex->box_style();
  if (!stretches(align, &item, false) && !percentage_item_size(p, style, false) &&
      !(p.limits.min_height && p.limits.min_height->has_percentage()) &&
      !(p.limits.max_height && p.limits.max_height->has_percentage())) return false;
  if (flex) {
    // Flexbox sizes its own lines. Only its physical main axis is
    // relevant here, including reversed and vertical writing modes.
    const auto& flow = *flex->css_style();
    return flow.wrap != FlexWrap::nowrap && !flex_detail::axes(flow).main.horizontal;
  }
  const auto& t = grid->grid_template();
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  if (!t.automatic_minimum || t.containment.contains_size(horizontal))
    return false;
  return std::ranges::any_of(grid->children(), [&](const auto& child) {
    return child && child->position() == Position::relative &&
           (depends_on_ratio(*child) || vertical_minimum(*child, scale) || relays_height(t, *child, scale));
  });
}

// A shared row can estimate an empty box's preferred inline size via
// probe_alignment(). With normal block alignment it does not impose
// stretch: the explicit minimum still permits a narrower standalone
// column. An actual stretch or specified block size is not an estimate.
void shared_ratio_minimum(const GridTemplate& t, const Element& item, Contribution& c) {
  const auto& p = item.grid_placement();
  if (!p.aspect_ratio || c.minimum < 0 || t.shares_axis(true)) return;
  const auto align = p.align_self == GridAlign::automatic ? t.align_items : p.align_self;
  const auto* box = dynamic_cast<const StyledElement*>(unwrap(&item));
  if (align != GridAlign::normal || !box || !box->children().empty() ||
      p.limits.width || p.limits.height || p.zeros.width || p.zeros.height) return;
  const auto& s = box->style();
  if (!s.percentage_size.width && !s.percentage_size.height &&
      s.preferred_size.width <= 0 && s.preferred_size.height <= 0)
    c.min_content = std::min(c.min_content, c.minimum);
}

} // namespace cgpui::grid_detail

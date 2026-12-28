#include "element_grid_probe_cache_internal.hpp"
#include "element_grid_feedback_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::grid_detail {

// Borrow only along the synchronous parent layout chain. Nothing
// survives a change of styles, text metrics, scale or layout input.
ProbeCache::ProbeCache(const ProbeCache* parent)
    : entries_(parent ? parent->entries_ : &owned_) {}

bool ProbeCache::measure(const GridTemplate& t, Item& item, LayoutInput input,
                         bool width, float basis, float& minimum) {
  const auto& grid = *input.parent_tracks->owner;
  const auto align = alignment(t, *item.element, width == (t.writing_mode == GridWritingMode::horizontal_tb));
  if (align == GridAlign::baseline || align == GridAlign::last_baseline ||
      (input.animation_state_store && unwrap(item.element, false) != &grid))
    return false;
  // A shared axis needs track positions, line names and the ancestor's
  // baseline context. These cannot be inferred from the available size.
  const auto& child = grid.grid_template();
  // Vertical Grid probes the physical height first. A subsequent width
  // measurement cannot reuse that layout, but the numeric contribution
  // at the same cross-axis estimate remains valid along this tree.
  const bool height_first = t.automatic_minimum && t.writing_mode != GridWritingMode::horizontal_tb;
  const bool cache = !child.shares_axis(true) && !child.shares_axis(false) &&
      unwrap(item.element, false) == &grid && SubjectStyle(*item.element).content_baseline == GridContentBaseline::none &&
      (height_first || relays_height(t, *item.element, input.scale) || input.parent_tracks->item_inline_space);
  if (!width && !cache) return false;
  const auto& c = input.constraints;
  const std::array key{basis, c.min_size.width, c.max_size.width, c.min_size.height, c.max_size.height,
                       input.parent_tracks->item_inline_space.value_or(-1)};
  if (cache) {
    const auto& entries = (*entries_)[&grid];
    const auto match = std::ranges::find_if(entries, [&](const Entry& e) {
      return width == e.width && key == e.constraints;
    });
    if (match != entries.end()) {
      minimum = match->minimum;
      item.measured = match->size;
      item.reusable_height = false;
      return true;
    }
  }
  if (width) {
    auto style = container_style(grid, input);
    Layout nested(grid, input, std::move(style));
    item.measured.width = nested.intrinsic_width(minimum);
  } else {
    item.measured = item.element->layout(input).size;
  }
  if (cache) (*entries_)[&grid].push_back({width, key, item.measured, minimum});
  return true;
}

} // namespace cgpui::grid_detail

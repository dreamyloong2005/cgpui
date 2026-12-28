#include "element_grid_layout_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Style container_style(const GridElement& grid, LayoutInput& input) {
  const auto& t = grid.grid_template();
  // A Grid parent already applied the overlay before resolving item
  // percentages, signed margins and baseline padding. A root Grid has
  // no such pass: start from the authored style on every reflow.
  Style box = t.automatic_minimum && !input.parent_tracks
      ? apply_style_overlay(grid.style_state().base, grid.inline_style()) : grid.style();
  box.padding = layout_insets(grid, box);
  if (input.parent_tracks && input.parent_tracks->owner == &grid) subgrid_box(box, input);
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  const Size room = stack_box_content_rect({.size = input.constraints.max_size}, box).size;
  auto& limits = input.constraints;
  const auto apply = [&](float& size, std::optional<float> percent, float available,
                         float& maximum, float& minimum, bool in_line, float inset) {
    const auto mode = in_line ? t.inline_sizing : t.block_sizing;
    const auto& z = grid.grid_placement().zeros;
    const bool zero = t.automatic_minimum && (in_line == horizontal ? z.width : z.height);
    if (zero || (percent && std::isfinite(maximum))) {
      size = zero ? 0 : positive(*percent) / 100 * maximum;
      if (size == 0) minimum = maximum = std::clamp(inset, minimum, maximum);
    } else if (mode == GridSizing::stretch && std::isfinite(available)) {
      size = available;
      if (!size) minimum = maximum = std::clamp(inset, minimum, maximum);
    } else if (in_line && mode == GridSizing::automatic &&
               size <= 0 && t.automatic_minimum &&
               (!input.parent_tracks || input.parent_tracks->owner != &grid) &&
               std::isfinite(available)) {
      size = available;
    }
  };
  const auto &p = box.padding, &m = box.margin;
  apply(box.preferred_size.width, box.percentage_size.width, room.width,
        limits.max_size.width, limits.min_size.width, horizontal,
        p.left + p.right + m.left + m.right);
  apply(box.preferred_size.height, box.percentage_size.height, room.height,
        limits.max_size.height, limits.min_size.height, !horizontal,
        p.top + p.bottom + m.top + m.bottom);
  Layout::resolve_container_limits(grid, input, box);
  contain_grid_size(grid, input, box);
  // External definite minima constrain auto-repeat for this measurement only.
  if (t.automatic_minimum && !input.parent_tracks)
    box.min_size = {std::max(box.min_size.width, limits.min_size.width),
                    std::max(box.min_size.height, limits.min_size.height)};
  resolve_container_ratio(grid, input, box);
  return box;
}

} // namespace cgpui::grid_detail

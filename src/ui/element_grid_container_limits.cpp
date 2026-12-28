#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {
namespace {

bool intrinsic(GridSizingLimits limits) {
  return limits.minimum != GridSizing::automatic || limits.maximum != GridSizing::automatic;
}

float& dimension(Size& size, bool width) {
  return width ? size.width : size.height;
}

} // namespace

// CSS Grid §5.2 / Sizing §3.2. Measure the tracks without the preferred
// size or limits in the queried direction. Do not run final placement or
// collect a nested snapshot: this is a contribution, not a layout pass.
void Layout::resolve_container_limits(const GridElement& root, LayoutInput& input, Style& style) {
  const auto& grid = root.grid_template();
  if (!intrinsic(grid.inline_limits) && !intrinsic(grid.block_limits)) return;
  const auto text = root.child_text_style();
  for (const auto& child : root.children()) {
    if (child) child->inherit_text_style(text);
  }
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  const auto* parent = input.parent_tracks;
  constexpr float inf = std::numeric_limits<float>::infinity();
  // Row contributions must use the constrained inline size (§12.1).
  for (bool columns : {true, false}) {
    const bool width = columns == horizontal;
    auto limits = columns ? grid.inline_limits : grid.block_limits;
    if (!intrinsic(limits) || (parent && parent->owner == &root && grid.shares_axis(columns))) continue;

    // CSS Sizing 4 §6.1: stretch targets the margin box. A definite
    // available size gives a limit even during auto-repeat measurement.
    // With no definite basis there is no stretch constraint for this pass.
    const float room = dimension(input.constraints.max_size, width);
    for (bool minimum : {true, false}) {
      auto& mode = minimum ? limits.minimum : limits.maximum;
      if (mode != GridSizing::stretch) continue;
      mode = GridSizing::automatic;
      if (std::isfinite(room))
        dimension(minimum ? style.min_size : style.max_size, width) = room;
    }
    if (!intrinsic(limits)) continue;

    auto natural = style;
    dimension(natural.preferred_size, width) = dimension(natural.min_size, width) = 0;
    dimension(natural.max_size, width) = inf;
    auto unconstrained = input;
    dimension(unconstrained.constraints.min_size, width) = 0;
    dimension(unconstrained.constraints.max_size, width) = inf;
    // Intrinsic min/max constraints also see an empty size-contained axis.
    std::optional<GridElement> empty;
    Layout probe(grid.containment.contains_size(columns) ? empty.emplace(grid) : root, unconstrained, natural);
    probe.size_tracks(width);

    const Axis& axis = columns ? probe.columns_ : probe.rows_;
    const auto& p = style.padding;
    const auto& m = style.margin;
    const float inset = width ? p.left + p.right + m.left + m.right
                              : p.top + p.bottom + m.top + m.bottom;
    const float min = positive(axis.min_extent() + inset);
    const float max = std::max(min, positive(axis.extent() + inset));
    const auto outer = [&](GridSizing mode) {
      if (mode == GridSizing::min_content) return min;
      if (mode == GridSizing::max_content) return max;
      return std::clamp(dimension(input.constraints.max_size, width), min, max);
    };
    if (limits.minimum != GridSizing::automatic)
      dimension(style.min_size, width) = outer(limits.minimum);
    if (limits.maximum != GridSizing::automatic) {
      const float cap = outer(limits.maximum);
      dimension(style.max_size, width) = cap;
      // A forced stretch from the enclosing grid cannot override max-size.
      auto& stretch = dimension(input.constraints.min_size, width);
      stretch = std::min(stretch, cap);
    }
  }
}

} // namespace cgpui::grid_detail

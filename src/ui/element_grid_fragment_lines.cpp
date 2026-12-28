#include "element_grid_fragment_tracks_internal.hpp"
#include "element_grid_breaks_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// For an ordinary row break, reserve only the first permitted run of
// each parallel line stack. A class A peer is not itself a line box.
// Avoid groups have separate lookahead, including Rule 3 relaxation.
void FragmentTrackPlan::prepare_lines(const FragmentTracks& items, const FragmentAxis& axis) {
  // Spanning items are stored on their terminal row. Mark every row
  // they cover before allowing an empty track to cross the page edge.
  vacant.resize(items.size());
  auto first = items.size();
  for (auto i = items.size(); i-- > 0;) {
    for (const auto& item : items[i]) first = std::min(first, item.first);
    vacant[i] = i < first;
  }
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (points[i] != GridBreak::automatic || points[i+1] == GridBreak::avoid) continue;
    bool can_break = false;
    double required = 0;
    for (const auto& item : items[i]) {
      if (item.first != i) continue;
      const auto* stack = item.nested;
      double need = axis.extent(item.bounds);
      if (stack && !item.grid && !avoid_inside(stack->layout.container_breaks, axis.host)) {
        const auto& rules = stack->layout.container_breaks;
        const auto count = stack->line_boxes ? static_cast<std::size_t>(std::max(1, rules.orphans.value_or(2))) : 1;
        if (count < stack->offsets.size() &&
            (stack->line_boxes || stack->layout.break_points(axis.host)[count] == GridBreak::automatic)) {
          // When no cut can satisfy both counts, prefer retaining the
          // requested prefix. The actual cut still prefers both limits.
          need = stack->offsets[count];
          can_break = true;
        }
      }
      required = std::max(required, item.inset + need);
    }
    if (!can_break || required >= tracks.sizes[i]) continue;
    if (prefixes.empty()) prefixes.resize(items.size(), -1);
    prefixes[i] = required;
  }
}

} // namespace cgpui::grid_detail

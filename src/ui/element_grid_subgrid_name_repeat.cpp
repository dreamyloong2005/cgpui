#include "element_grid_subgrid_internal.hpp"
#include "grid_repeat_order_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::grid_detail {
namespace {

bool name_repeat(const GridRepeat& g, std::size_t lines) {
  return g.tracks.empty() && !g.names.empty() && static_cast<std::size_t>(g.before) <= lines;
}

} // namespace

// Both automatic spans (§8) and the space left for auto-fill (§7.2.3.2)
// depend on the same fixed lines, including repeats after auto-fill.
std::size_t fixed_line_count(const GridLineNames& names, std::span<const GridRepeat> groups) {
  // A named anchor can lie INT_MAX lines beyond the explicit grid.
  // Saturate only when the span can reach the opposite supported edge.
  constexpr std::size_t limit = std::numeric_limits<int>::max() + 2U * axis_limit + 1;
  auto count = std::min(names.size(), limit);
  for (const auto& g : groups) {
    if (!name_repeat(g, names.size())) continue;
    // Typed boundary sets are local lines outside the repeated pattern,
    // including when an auto-fill has no room for even one copy.
    if (!g.before_names.empty()) ++count;
    if (!g.after_names.empty()) ++count;
    if (count >= limit) return limit;
    if (g.mode != GridTrack::Repeat::fixed) continue;
    const auto copies = static_cast<std::size_t>(std::max(g.count, 1));
    if (g.names.size() > (limit - count) / copies) return limit;
    count += g.names.size() * copies;
  }
  return count;
}

void append_subgrid_names(GridLineNames& lines, const GridLineNames& names,
                          std::span<const GridRepeat> groups) {
  const auto slots = lines.size() - std::min(lines.size(), fixed_line_count(names, groups));
  std::size_t i = 0, n = 0;
  const auto append = [&](const auto& line) {
    auto& dest = lines[i++];
    dest.insert(dest.end(), line.begin(), line.end());
  };
  const RepeatOrder order(groups, names.size());
  for (std::size_t index = 0; index < order.size(); ++index) {
    const auto& g = groups[order[index]];
    if (!name_repeat(g, names.size())) continue;
    while (n < static_cast<std::size_t>(g.before) && i < lines.size()) append(names[n++]);
    if (i < lines.size() && !g.before_names.empty()) append(g.before_names);
    if (i == lines.size()) return;
    const auto count = g.mode == GridTrack::Repeat::fill
        ? slots / g.names.size() : static_cast<std::size_t>(std::clamp(g.count, 1, axis_limit + 1));
    // Unlike a track repeat, successive name repeats never merge their
    // end and start lists. An empty set consumes an entire line too.
    for (std::size_t k = 0; k < count; ++k) {
      for (const auto& line : g.names) {
        if (i == lines.size()) return;
        append(line);
      }
    }
    if (i < lines.size() && !g.after_names.empty()) append(g.after_names);
  }
  while (n < names.size() && i < lines.size()) append(names[n++]);
}

} // namespace cgpui::grid_detail

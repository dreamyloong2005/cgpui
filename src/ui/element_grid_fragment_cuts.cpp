#include "element_grid_fragment_cuts_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

FragmentCuts::Cut FragmentCuts::choose(float start, float room, float page) {
  const auto count = tracks.sizes.size();
  const float limit = std::min(start + room, extent);
  Cut preferred{start, start}, relaxed = preferred, fallback = preferred;
  // Class A between tracks; class C at the content edges. Never
  // charge either fragment the gutter between two tracks (§11.1).
  for (auto i = next; !monolithic && count && i <= count; ++i) {
    const float line = i == count ? extent : tracks.offsets[i];
    const bool boundary = i && i < count;
    const bool force = boundary && points[i] == GridBreak::force;
    if (line < start || (line == start && !force)) {
      next = i + 1;
      continue;
    }
    const float edge = i ? tracks.offsets[i-1] + tracks.sizes[i-1] : line;
    const float end = std::min(edge, line);
    if (end > limit || end > extent) break;
    if (end < start || (end == start && !force)) continue;
    const Cut here{end, boundary ? std::min(line, extent) : end, force};
    if (force) {
      next = i + 1; // A forced zero-size row must still advance.
      return here;
    }
    fallback = here;
    if (boundary ? points[i] == GridBreak::avoid : avoid_edges) continue;
    relaxed = here;
    // CSS Break §4.4 Rule 3: count only lines in this fragment
    // before the cut. 'next' is the first boundary after start.
    const auto orphans = static_cast<std::size_t>(std::max(1, rules.orphans.value_or(2)));
    const auto widows = static_cast<std::size_t>(std::max(1, rules.widows.value_or(2)));
    if (!lines || !boundary || (i - next + 1 >= orphans && count - i >= widows)) preferred = here;
  }
  if (limit == extent) return {extent, extent};
  if (preferred.end > start) return preferred;
  if (relaxed.end > start) return relaxed; // Drop Rule 3 before Rules 1, 2 and 4.
  if (room < page) return {start, start}; // Try a fresh page before dropping avoidance.
  if (fallback.end > start) return fallback;
  return {limit, limit};
}

} // namespace cgpui::grid_detail

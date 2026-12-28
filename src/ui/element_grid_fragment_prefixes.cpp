#include "element_grid_fragment_tracks_internal.hpp"
#include "element_grid_breaks_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <typeinfo>

namespace cgpui::grid_detail {
// CSS Break §§4.3–4.4. Before dropping an avoid at a parent line,
// look for an allowed cut in the item. Measure to the near side of
// the gutter, just as in grid_clips. The child chooses its own actual
// cut later, possibly a later one if it has enough room.
static std::optional<double> first_cut(const FragmentSources& child, GridFragmentainer host, bool forced_only) {
  const auto& layout = child.layout;
  const auto& tracks = child.columns ? layout.columns : layout.rows;
  const auto points = layout.break_points(host, child.columns);
  if (points.size() != tracks.sizes.size() + 1 || child.offsets.size() != tracks.sizes.size()) return {};
  for (std::size_t i = 1; i < tracks.sizes.size(); ++i) {
    const double edge = child.offsets[i-1] + tracks.sizes[i-1];
    if (points[i] == GridBreak::force ||
        (!forced_only && edge > 0 && points[i] == GridBreak::automatic)) return edge;
  }
  return {};
}

bool empty_first_fragment(const FragmentItem& item, GridFragmentainer host) {
  return item.nested && first_cut(*item.nested, host, true) == 0;
}

void FragmentTrackPlan::prepare_prefixes(const GridElement& root, const FragmentTracks& items,
                                         const FragmentAxis& axis) {
  if (!avoid_edges) prepare_lines(items, axis);
  if (!avoid_edges && std::ranges::find(points, GridBreak::avoid) == points.end()) return;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const bool following = i + 1 < items.size() && points[i+1] == GridBreak::avoid;
    if (!avoid_edges && !following && (!i || points[i] != GridBreak::avoid)) continue;
    double required = 0;
    bool cut = false;
    for (const auto& item : items[i]) {
      if (item.first != i) continue;
      // An empty stretched background has no content to keep together.
      // It can follow a peer across a break unless protected itself.
      const auto& box = *root.children()[item.index];
      if (!avoid_edges && typeid(box) == typeid(StyledElement) && !item.inset &&
          axis.extent(item.bounds) == item.size && !avoid_inside(box.grid_placement().breaks, axis.host)) {
        const auto& block = static_cast<const StyledElement&>(box);
        if (block.children().empty() &&
            !preferred_item_size(box.grid_placement(), block.style(), axis.width, item.size)) continue;
      }
      const auto edge = item.nested ? first_cut(*item.nested, axis.host, avoid_edges || following)
                                    : std::nullopt;
      cut |= edge.has_value();
      // Parallel flows do not inherit the child's internal break.
      required = std::max(required, item.inset + edge.value_or(axis.extent(item.bounds)));
    }
    if (!cut || required > tracks.sizes[i]) continue;
    if (prefixes.empty()) prefixes.resize(items.size(), -1);
    prefixes[i] = required;
  }
}

// Look ahead once per avoid run. After moving the run to a fresh
// fragmentainer, only relax individual boundaries that still don't fit.
double FragmentTrackPlan::run_size(std::size_t index) const {
  auto last = index;
  for (;;) {
    const double start = offsets[last] - offsets[index];
    if (!prefixes.empty() && prefixes[last] >= 0) return start + prefixes[last];
    if (index && points[index] == GridBreak::avoid) return tracks.sizes[index];
    if (last + 1 == tracks.sizes.size())
      return !index && avoid_edges ? extent - offsets.front() : start + tracks.sizes[last];
    if (points[last+1] != GridBreak::avoid) return start + tracks.sizes[last];
    ++last;
  }
}

} // namespace cgpui::grid_detail

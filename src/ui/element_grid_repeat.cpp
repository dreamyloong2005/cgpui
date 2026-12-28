#include "element_grid_internal.hpp"
#include "element_grid_repeat_measure_internal.hpp"
#include "grid_repeat_order_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {
using Mode = GridTrack::Repeat;

void merge(AxisSpec& axis, const std::vector<std::string>& names) {
  auto& line = axis.names.back();
  line.insert(line.end(), names.begin(), names.end());
}

// §5.4 drops lines, not names on the last retained line. Consume the
// leading names of the next copy, but stop before its first dropped track.
bool append(AxisSpec& axis, std::span<const GridTrack> pattern, Mode mode,
            int count, const RepeatMeasure& measure, const GridLineNames& names) {
  if (pattern.empty()) return true;
  if (mode != Mode::fixed) {
    axis.auto_repeat = true;
    count = measure.count(pattern);
  }
  for (int copy = 0; copy < std::max(count, 1); ++copy) {
    for (std::size_t n = 0; n <= pattern.size(); ++n) {
      if (n < names.size()) merge(axis, names[n]);
      if (n == pattern.size()) break;
      if (axis.count() >= track_limit) return false;
      axis.tracks.push_back(pattern[n]);
      axis.auto_fit.push_back(mode == Mode::fit);
      axis.names.emplace_back();
    }
  }
  return true;
}
} // namespace

void repeat_tracks(AxisSpec& axis, std::span<const GridTrack> list,
                   std::span<const GridRepeat> groups) {
  const RepeatOrder order(groups, list.size());
  const RepeatMeasure measure(axis, list, groups, order);
  axis.names.emplace_back();
  for (std::size_t i = 0, next = 0; i <= list.size(); ++i) {
    while (next < order.size() && static_cast<std::size_t>(groups[order[next]].before) == i) {
      const auto& g = groups[order[next++]];
      merge(axis, g.before_names);
      if (!append(axis, g.tracks, g.mode, g.count, measure, g.names)) return;
      merge(axis, g.after_names);
    }
    if (i == list.size()) break;
    const auto& t = list[i];
    if (!append(axis, list.subspan(i, 1), t.repeat_mode, t.repetitions, measure, {})) return;
  }
}

} // namespace cgpui::grid_detail

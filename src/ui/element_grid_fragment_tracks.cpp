#include "element_grid_fragment_tracks_internal.hpp"
#include "element_grid_fragment_items_internal.hpp"

#include <cmath>

namespace cgpui::grid_detail {

// Keep accumulated positions in double until a page-local edge must
// be compared with the supplied float size. Snap only exact matches at
// that precision, so a fresh page cannot start with a residual fraction.
double FragmentAxis::advance(double position, float length) const {
  const double within = position < fragment_start ? position - fragment_start : std::fmod(position, page);
  if (static_cast<float>(within + length) == page) return position + (page - within);
  return position + length;
}

bool FragmentTrackPlan::valid() const {
  const auto count = tracks.sizes.size();
  if (offsets.size() != count || points.size() != count + 1 || !std::isfinite(extent)) return false;
  if (extent < 0) return false;
  double previous = 0;
  for (std::size_t i = 0; i < count; ++i) {
    if ((i && offsets[i] < previous) || !(tracks.sizes[i] >= 0)) return false;
    previous = offsets[i] + tracks.sizes[i];
    if (!std::isfinite(previous)) return false;
  }
  return true; // Alignment and intrinsic minima can overflow either edge.
}

FragmentTrackPlan::Start FragmentTrackPlan::start(
    std::size_t index, double cursor, double previous, double stop, bool can_split) const {
  const double need = run_size(index);
  // A fresh fragmentainer cannot contain this intrinsic track either.
  // An avoid on the following line cannot keep the run on one page.
  // Only the current item's own avoidance or a break before it defers it.
  const bool empty = !vacant.empty() && vacant[index] && points[index+1] != GridBreak::avoid;
  const bool split = (empty || (can_split && tracks.sizes[index] > page)) && !avoid_edges &&
      points[index] == GridBreak::automatic;
  double within = cursor < previous ? cursor - previous : std::fmod(cursor, page);
  if (!index) {
    // Class C: alignment space belongs to the content box, not to a
    // gutter. Keep it on the first page when breaking before the tracks.
    const double leading = offsets.front();
    if (leading < 0 || cursor < previous) return {cursor + leading, false};
    if (within && within + leading + (avoid_edges ? need : 0) > page) cursor += page - within;
    cursor += leading;
    within = std::fmod(cursor, page);
    if (!split && within && static_cast<float>(within + need) > page) cursor += page - within;
    // A deferred initial run can start with an empty track. Its start
    // is on a fresh page, without an intervening internal Grid cut.
    return {cursor, false, need > 0 && !std::fmod(cursor, page)};
  }
  const double gap = offsets[index] - (offsets[index-1] + tracks.sizes[index-1]);
  // A natural break past the clipped end cannot improve the fit.
  if (cursor >= stop - page && points[index] != GridBreak::force) return {cursor + gap, false};
  // Break §4.5: an empty run that fits belongs at the end of the
  // earlier page. Defer consuming this boundary until a cut is needed.
  if (!within && cursor > previous)
    return {cursor, gap > 0 || need > 0 || points[index] == GridBreak::force};
  if (split && static_cast<float>(within + gap) < page) return {cursor + gap, false};
  if (points[index] == GridBreak::force || static_cast<float>(within + gap + need) > page)
    return {cursor + (page - within), true};
  return {cursor + gap, false};
}

double FragmentTrackPlan::finish(double cursor, double first) const {
  const double end = offsets.empty() ? 0 : offsets.back() + tracks.sizes.back();
  // An internal break consumes trailing free space before adding new
  // space. A deferral before the first track does not consume it.
  const double used = offsets.empty() ? 0 : std::max(end, cursor - first + offsets.front());
  const double trailing = static_cast<float>(used) >= extent ? 0 : extent - used;
  const double within = std::fmod(cursor, page);
  if (within && within + trailing > page) cursor += page - within;
  return cursor + trailing;
}

} // namespace cgpui::grid_detail

#include "element_grid_fragment_spans_internal.hpp"
#include "element_grid_fragment_projection_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

// Grid §13 does not prescribe the exact break-selection algorithm. Use
// the last allowed child class A boundary that fits, stopping at the first
// forced one. A parent line is not by itself a break inside a child track.
std::size_t boundary(const GridUsedTracks& tracks, std::span<const GridBreak> points,
                     std::size_t first, double limit, bool relax) {
  auto preferred = first, fallback = first;
  for (auto i = first + 1; i < tracks.sizes.size(); ++i) {
    if (tracks.offsets[i-1] + tracks.sizes[i-1] > limit) break;
    if (points[i] == GridBreak::force) return i;
    fallback = i;
    if (points[i] != GridBreak::avoid) preferred = i;
  }
  return relax && preferred == first ? fallback : preferred;
}

} // namespace

Result<double> FragmentSpans::nested(const FragmentAxis& axis, const FragmentItem& item,
    float origin, double position, std::span<const std::size_t> remaining, FragmentWriter& writer) const {
  const auto length = axis.extent(item.bounds);
  const auto forced = [&](std::size_t line) {
    return points[line] == GridBreak::force && tracks.offsets[line-1] + tracks.sizes[line-1] < origin + length;
  };
  if (std::ranges::none_of(remaining, forced)) return axis.slice(item, position, writer);
  const auto& child = item.nested->layout;
  const bool columns = item.nested->columns;
  const auto& inner = columns ? child.columns : child.rows;
  const auto breaks = child.break_points(axis.host, columns);
  if (breaks.size() != inner.sizes.size()+1 || inner.offsets.size() != inner.sizes.size())
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid nested Grid break data"});

  // A local plan, never the continuous snapshot, carries the chosen lines
  // into either whole-subtree clipping or recursive parallel pagination.
  FragmentProjection projected{child};
  auto& plan = projected.layout;
  const auto force = [&](std::size_t line) {
    const auto i = static_cast<int>(line);
    plan.item_breaks.push_back({i, i+1, i, i+1, {.before=GridBreak::force},
        columns ? GridBreakAxis::columns : GridBreakAxis::rows});
  };
  std::size_t first = 0;
  double dest = position;
  float source = 0;
  for (const auto cut : remaining) {
    if (!forced(cut)) continue;
    // A side-specific break can skip a page. It is not an opportunity
    // to fit another track of a child spanning this forced parent cut.
    const bool blank = std::ranges::binary_search(blank_before, cut);
    const double next = starts[cut] - (blank ? axis.page : 0);
    const double edge = starts[cut-1] + tracks.sizes[cut-1];
    while (dest < next) {
      const double room = axis.page - std::fmod(dest, axis.page);
      const bool last = dest + room >= next;
      const double limit = source + (last ? std::min(room, edge - dest) : room);
      if (limit >= length) break;
      const auto line = boundary(inner, breaks, first, limit, !last && room == axis.page);
      if (line == first) {
        // CSS Break §4.4: move the unbroken run, not the fragments
        // already placed in earlier pages or any parallel siblings.
        if (!last && room == axis.page)
          return std::unexpected(Error{ErrorCode::invalid_argument, "Nested continuation needs an internal break"});
        const auto resume = last ? starts[cut] : dest + room;
        if (!first) {
          position = resume;
        } else {
          if (projected.earliest.empty()) projected.earliest.resize(inner.sizes.size());
          if (!projected.earliest[first]) force(first);
          projected.earliest[first] = static_cast<std::size_t>(resume / axis.page);
        }
      } else {
        if (last && breaks[line] != GridBreak::force) force(line);
        if (last && blank) {
          if (projected.earliest.empty()) projected.earliest.resize(inner.sizes.size());
          projected.earliest[line] = static_cast<std::size_t>(starts[cut] / axis.page);
        }
        first = line;
        source = inner.offsets[first];
      }
      dest = last ? starts[cut] : dest + room;
    }
  }
  if (!columns) plan.row_breaks = plan.break_points(GridFragmentainer::page);
  return axis.slice(item, position, writer, &projected);
}

} // namespace cgpui::grid_detail

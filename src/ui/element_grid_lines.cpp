#include "element_grid_model_internal.hpp"

#include <algorithm>
#include <cstdint>

namespace cgpui::grid_detail {
namespace {

// A valid 32-bit line and a valid 32-bit span can sum outside int.
// Keep the authored endpoints until we can clamp the area as a whole.
using Line = std::int64_t;

Line occurrence(const AxisSpec& axis, const std::string& name, Line nth,
                Line from, int step) {
  // For a named span, implicit lines are assumed to have the name only
  // on the side of the explicit grid toward which the search proceeds.
  // A starting line outside the opposite edge can be many tracks away.
  from = step > 0 ? std::max<Line>(-1, from) : std::min<Line>(axis.count() + 1, from);
  for (;;) {
    from += step;
    // All remaining implicit lines match; never iterate an authored nth.
    if (from < 0 || from > axis.count()) return from + (nth - 1) * step;
    const auto& names = axis.names[static_cast<std::size_t>(from)];
    if (std::ranges::find(names, name) != names.end() && --nth == 0) return from;
  }
}

std::optional<Line> line(Line number, const std::string& name, const AxisSpec& axis,
                         const std::string& area, bool end) {
  if (name.empty() && number != 0)
    return number > 0 ? number - 1 : axis.count() + 1 + number;
  const auto& key = name.empty() ? area : name;
  if (key.empty()) return {};
  if (number == 0) {
    const auto suffix = key + (end ? "-end" : "-start");
    for (int i = 0; i <= axis.count(); ++i) {
      const auto& names = axis.names[i];
      if (std::ranges::find(names, suffix) != names.end()) return i;
    }
  }
  return number < 0 ? occurrence(axis, key, -number, axis.count() + 1, -1)
                    : occurrence(axis, key, std::max<Line>(1, number), -1, 1);
}

} // namespace

Range resolve(const GridAxisPlacement& p, const AxisSpec& axis,
              const std::string& area, bool absolute, std::size_t automatic) {
  auto start = line(p.start, p.start_name, axis, area, false);
  auto end = line(p.end, p.end_name, axis, area, true);
  // §8.3.1: drop a coincident end before inferring the span. A subgrid's
  // automatic span can exceed one. Out-of-flow edges use §10.1 instead.
  if (!absolute && start && start == end) end.reset();
  // A subgrid's local repeat count times its pattern length can exceed
  // the integer range of a single authored span. Keep both endpoints wide.
  const Line span = !p.explicit_span && p.span == 1 && p.span_name.empty()
      ? static_cast<Line>(automatic) : std::max(1, p.span);
  if (!start && !end) {
    const int limit = axis.inherited ? axis.count() : axis_limit;
    return {unplaced, p.span_name.empty() ? static_cast<int>(std::min<Line>(span, limit)) : 1};
  }
  if (!end) end = p.span_name.empty() ? *start + span
      : occurrence(axis, p.span_name, span, *start, 1);
  if (!start) start = p.span_name.empty() ? *end - span
      : occurrence(axis, p.span_name, span, *end, -1);
  if (*end < *start) std::swap(*start, *end);
  const int low = axis.inherited ? 0 : -track_limit;
  const int high = axis.inherited ? axis.count() : track_limit;
  if (absolute) {
    // §10.1: out-of-grid lines must remain outside for padding fallback.
    const int first = static_cast<int>(std::clamp<Line>(*start, low - 1, high + 1));
    const int last = static_cast<int>(std::clamp<Line>(*end, low - 1, high + 1));
    return {first, last - first};
  }
  // §5.4 and §9: truncate partial overlaps and pin completely outlying
  // items to a single track at the corresponding edge.
  const int first = static_cast<int>(std::clamp<Line>(*start, low, high - 1));
  const int last = static_cast<int>(std::clamp<Line>(*end, first + 1, high));
  return {first, last - first};
}

} // namespace cgpui::grid_detail

#include "element_grid_position_internal.hpp"

namespace cgpui::grid_detail {

// Grid §§8.3.1, 10.1: use the same real lines for continuous layout
// and the containing block after fragmentation. Never make tracks.
PositionedLines positioned_lines(const GridAxisPlacement& p, const std::string& area,
                                 const AxisSpec& spec, int count, int before, std::span<const Sizing> sizing) {
  const auto range = resolve(p, spec, area, true);
  if (!range.definite()) return {};
  int from = range.start + before;
  const bool coincident = !range.span && from >= 0 && from < count;
  const int to = range.end() + before + (coincident ? 1 : 0);
  const bool span = p.explicit_span || p.span != 1 || !p.span_name.empty();
  PositionedLines result;
  if ((range.span || coincident) && to >= 0 && to <= count &&
      (span || p.end || !p.end_name.empty() || !area.empty()))
    result.to = to;
  if (from >= 0 && from <= count && (span || p.start || !p.start_name.empty() || !area.empty())) {
    while (from < static_cast<int>(sizing.size()) && sizing[from].collapsed) ++from;
    result.from = from;
  }
  return result;
}

} // namespace cgpui::grid_detail

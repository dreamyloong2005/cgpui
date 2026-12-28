#include "element_grid_fragment_absolute_internal.hpp"
#include "element_grid_fragment_spans_internal.hpp"
#include "element_grid_fragment_static_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// Position §3.5.3, Break §5.5. Position once in the unrolled containing
// block. Each subject has its own parallel flow, independent of Grid cuts.
Result<void> fragment_absolute(const FragmentAxis& axis, const GridElement& root, const FragmentSources& sources,
                               const FragmentViewport& viewport, Rect content, double first, double end,
                               FragmentWriter& writer) {
  const FragmentMarkers markers(sources, viewport, writer);
  for (const auto& anchor : sources.anchors) {
    const auto& child = *anchor.child;
    const auto bounds = child.layout_bounds();
    if (!bounds || !std::isfinite(axis.extent(*bounds)) || axis.extent(*bounds) < 0)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid positioned fragment box"});
    const bool outside = writer.external_unfragmented && child.grid_placement().external_containing_block;
    const auto dest = positioned_destination(axis, root, anchor, viewport, content, first, end, markers);
    double at = dest.at;
    if (!std::isfinite(at) || !std::isfinite(dest.length))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid positioned fragment destination"});
    const auto depth = writer.path.size();
    writer.path.push_back(anchor.index);
    writer.path.insert(writer.path.end(), anchor.descendants.begin(), anchor.descendants.end());
    float consumed = 0;
    const float length = std::min(dest.length, axis.extent(*bounds));
    while (at < axis.stop) {
      const double used = at < axis.fragment_start ? at - axis.fragment_start : std::fmod(at, axis.page);
      const float left = length - consumed;
      const float amount = outside ? left : std::min(left, static_cast<float>(axis.page - used));
      if (left && (!(amount > 0) || consumed + amount == consumed))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Positioned fragment made no progress"});
      const auto part = fragment_interval(axis, *bounds, consumed, amount);
      const auto next = axis.slice({anchor.index, 0, part}, at, writer);
      if (!next) return std::unexpected(next.error());
      if (!outside) writer.overflow = std::max(writer.overflow, *next);
      if (amount == left) {
        if (dest.length > length) {
          auto extended = extend_positioned_fill(axis, writer, *next, dest.at + dest.length);
          if (!extended) return extended;
        }
        break;
      }
      at = *next;
      consumed += amount;
    }
    writer.path.resize(depth);
  }
  return {};
}

} // namespace cgpui::grid_detail

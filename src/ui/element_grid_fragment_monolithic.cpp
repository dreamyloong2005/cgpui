#include "element_grid_fragment_position_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Result<double> paginate_monolithic(const FragmentAxis& axis, const GridElement& root, const GridLayout& layout,
    const FragmentSources& sources, const FragmentTracks& items, double cursor, FragmentWriter& writer) {
  const auto& tracks = sources.columns ? layout.columns : layout.rows;
  const float size = axis.extent(layout.content);
  if (tracks.sizes.size() != items.size() || sources.offsets.size() != items.size() ||
      !(size >= 0) || !std::isfinite(size))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid size-contained Grid geometry"});
  // The viewport already deferred the box if needed. Preserve all
  // offsets and gutters when graphically slicing an oversized box.
  const auto end = axis.advance(cursor, size);
  if (end / axis.page > 65536)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Too many fragmentainers"});
  const std::vector<GridBreak> no_breaks;
  FragmentSpans spans{tracks, no_breaks};
  for (std::size_t i = 0; i < items.size(); ++i) {
    const double start = cursor + sources.offsets[i];
    if (!std::isfinite(start) || !(std::min(start + tracks.sizes[i], axis.stop) / axis.page <= 65536))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid size-contained Grid track"});
    spans.starts.push_back(start);
    auto placed = place_track(axis, root, items[i], spans, writer);
    if (!placed) return std::unexpected(placed.error());
  }
  writer.overflow = std::max(writer.overflow, end);
  return end;
}

} // namespace cgpui::grid_detail

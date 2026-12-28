#include "cgpui/ui/grid_zoom.hpp"
#include "grid_calculation_internal.hpp"

#include <cmath>

namespace cgpui {
namespace {

bool scale(std::vector<GridTrack>& list, float factor) {
  using K = GridTrack::Kind;
  for (auto& t : list) {
    const auto max = t.kind == K::minmax ? t.maximum : t.kind;
    if (max == K::pixels || max == K::fit_content) t.value *= factor;
    if (t.kind == K::minmax && t.minimum == K::pixels) t.lower *= factor;
    t.offset *= factor;
    t.lower_offset *= factor;
    if (!grid_detail::Formula::zoom(t.calculation, factor) ||
        !grid_detail::Formula::zoom(t.lower_calculation, factor)) return false;
    if (!std::isfinite(t.value) || !std::isfinite(t.lower) ||
        !std::isfinite(t.offset) || !std::isfinite(t.lower_offset)) return false;
  }
  return true;
}

std::unexpected<Error> invalid_zoom() {
  return std::unexpected(Error{ErrorCode::invalid_argument, "invalid zoom or track overflow"});
}

} // namespace

Result<GridTemplate> zoom_grid_template(GridTemplate grid, float factor) {
  if (!(factor > 0) || !std::isfinite(factor)) return invalid_zoom();
  for (auto* list : {&grid.columns, &grid.rows, &grid.auto_columns, &grid.auto_rows})
    if (!scale(*list, factor)) return invalid_zoom();
  for (auto* groups : {&grid.column_repeats, &grid.row_repeats})
    for (auto& group : *groups)
      if (!scale(group.tracks, factor)) return invalid_zoom();
  for (auto* gap : {&grid.column_gap, &grid.row_gap}) {
    if (!*gap) continue;
    **gap *= factor;
    if (!std::isfinite(**gap)) return invalid_zoom();
  }
  if (!grid_detail::Formula::zoom(grid.column_gap_calculation, factor) ||
      !grid_detail::Formula::zoom(grid.row_gap_calculation, factor)) return invalid_zoom();
  return grid;
}

Result<std::string> unzoom_grid_tracks(const GridUsedTracks& tracks, float factor) {
  if (!(factor > 0) || !std::isfinite(factor)) return invalid_zoom();
  auto result = tracks;
  for (auto& size : result.sizes) {
    size /= factor;
    if (!std::isfinite(size)) return invalid_zoom();
  }
  return result.resolved_css();
}

} // namespace cgpui

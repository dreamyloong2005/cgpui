#include "cgpui/ui/element_builder_core.hpp"

#include "element_grid_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {

ElementBuilder grid() {
  return div().grid();
}

GridTemplate& ElementBuilder::ensure_grid() {
  flex_.reset();
  if (!grid_) grid_ = std::make_unique<GridTemplate>();
  kind_ = Kind::grid;
  return *grid_;
}

GridPlacement& ElementBuilder::ensure_placement() {
  if (!placement_) placement_ = std::make_unique<GridPlacement>();
  return *placement_;
}

ElementBuilder ElementBuilder::grid() && {
  ensure_grid();
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_cols(int count) && {
  return std::move(*this).grid_cols(std::vector<GridTrack>(
      std::clamp(count, 1, grid_detail::track_limit)));
}

ElementBuilder ElementBuilder::grid_rows(int count) && {
  return std::move(*this).grid_rows(std::vector<GridTrack>(
      std::clamp(count, 1, grid_detail::track_limit)));
}

ElementBuilder ElementBuilder::grid_cols(std::vector<GridTrack> tracks) && {
  auto& options = ensure_grid();
  options.columns = std::move(tracks);
  options.column_repeats.clear();
  options.subgrid_columns = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_rows(std::vector<GridTrack> tracks) && {
  auto& options = ensure_grid();
  options.rows = std::move(tracks);
  options.row_repeats.clear();
  options.subgrid_rows = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_start(int line) && {
  auto& axis = ensure_placement().column;
  axis.start_name.clear();
  axis.start = line;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_end(int line) && {
  auto& axis = ensure_placement().column;
  axis.end_name.clear();
  axis.end = line;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_start(int line) && {
  auto& axis = ensure_placement().row;
  axis.start_name.clear();
  axis.start = line;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_end(int line) && {
  auto& axis = ensure_placement().row;
  axis.end_name.clear();
  axis.end = line;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_span(int count) && {
  auto& axis = ensure_placement().column;
  axis.span_name.clear();
  axis.explicit_span = true;
  axis.span = count;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_span(int count) && {
  auto& axis = ensure_placement().row;
  axis.span_name.clear();
  axis.explicit_span = true;
  axis.span = count;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_span_full() && {
  ensure_placement().column = {.start = 1, .end = -1};
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_span_full() && {
  ensure_placement().row = {.start = 1, .end = -1};
  return std::move(*this);
}

} // namespace cgpui

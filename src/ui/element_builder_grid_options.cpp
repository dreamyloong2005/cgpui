#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::css_grid() && {
  return std::move(*this).grid_template(GridTemplate::css());
}

ElementBuilder ElementBuilder::grid_placement(GridPlacement placement) && {
  placement.stack_level_zero |= ensure_placement().stack_level_zero;
  placement.explicit_zero_z_index |= ensure_placement().explicit_zero_z_index;
  placement.relative_container |= ensure_placement().relative_container;
  const auto& flags = ensure_placement().explicit_insets;
  auto& p = placement.explicit_insets;
  p = {p.left || flags.left, p.right || flags.right,
       p.top || flags.top, p.bottom || flags.bottom};
  const auto& prior = ensure_placement().zeros;
  auto& z = placement.zeros;
  z = {z.width || prior.width, z.height || prior.height,
       z.min_width || prior.min_width, z.min_height || prior.min_height};
  ensure_placement() = std::move(placement);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_breaks(GridBreaks breaks) && {
  ensure_placement().breaks = breaks;
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_auto_margins(GridAutoMargins margins) && {
  ensure_placement().auto_margins = margins;
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_template(GridTemplate tracks) && {
  ensure_grid() = std::move(tracks);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_auto_flow(GridAutoFlow flow) && {
  ensure_grid().flow = flow;
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_auto_cols(std::vector<GridTrack> tracks) && {
  ensure_grid().auto_columns = std::move(tracks);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_auto_rows(std::vector<GridTrack> tracks) && {
  ensure_grid().auto_rows = std::move(tracks);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_areas(std::vector<std::string> rows) && {
  ensure_grid().areas = std::move(rows);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_area(std::string name) && {
  ensure_placement().area = std::move(name);
  return std::move(*this);
}

ElementBuilder ElementBuilder::grid_order(int order) && {
  ensure_placement().order = order;
  return std::move(*this);
}

ElementBuilder ElementBuilder::subgrid_cols() && {
  ensure_grid().subgrid_columns = true;
  return std::move(*this);
}

ElementBuilder ElementBuilder::subgrid_rows() && {
  ensure_grid().subgrid_rows = true;
  return std::move(*this);
}

} // namespace cgpui

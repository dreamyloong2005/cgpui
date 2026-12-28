#pragma once

#include "cgpui/ui/grid_css.hpp"

namespace cgpui::grid_css {

std::string number(float value);
std::string alignment_text(GridAlign value, bool unsafe, bool self);
std::string alignment_text(GridDistribution value, bool unsafe);
std::string edge_text(const GridPlacement& item);
std::string z_index_text(const GridPlacement& item);
std::string break_text(const GridBreaks& breaks);
std::string item_minima_text(const GridPlacement& item);
std::string item_sizes_text(const GridPlacement& item);
std::string container_sizes_text(const GridTemplate& grid);
std::string containment_value(const GridContainment& value, bool compact);
std::string container_type_value(GridSizeContainment type);
std::string lane_style_text(const GridLaneStyle& style);
std::string ratio_text(GridAspectRatio ratio);
std::string escape(std::string_view text, bool quoted = false);
std::string line_names_text(std::span<const std::string> names);
std::string size_text(GridTrack track);
std::string pattern_text(const GridRepeat& group, int copies);
std::string track_text(const GridTemplate& grid, bool columns);
std::string implicit_grid_css(const GridTemplate& grid);

} // namespace cgpui::grid_css

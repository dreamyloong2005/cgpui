#pragma once

#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

struct LogicalAxis { bool width, reversed; };

[[nodiscard]] LogicalAxis logical_axis(const GridCssContext& context, bool line);
void logical_limit(std::string_view name, Cursor& in, GridPlacement& item);
void logical_edges(std::string_view name, Cursor& in, GridPlacement& item);

} // namespace cgpui::grid_css

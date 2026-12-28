#pragma once

#include "cgpui/ui/grid_placement.hpp"

namespace cgpui::grid_detail {
[[nodiscard]] GridAlign flow_alignment(GridAlign value, bool reverse);
} // namespace cgpui::grid_detail

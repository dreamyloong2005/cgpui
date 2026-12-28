#pragma once

#include "cgpui/ui/grid_template.hpp"

namespace cgpui::grid_detail {
[[nodiscard]] GridDistribution track_distribution(GridDistribution alignment, bool reverse);
[[nodiscard]] float stacking_origin(GridDistribution alignment, float room, bool reverse);
} // namespace cgpui::grid_detail

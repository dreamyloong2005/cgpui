#pragma once

#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] float scroll_baseline(const Element&, const Style*, Size, bool width,
                                    float baseline, bool port);

[[nodiscard]] std::optional<GridAlign> content_group(const GridTemplate&, const Element&, bool columns);
[[nodiscard]] GridAlign baseline_alignment(const GridTemplate&, const Element&, bool columns);

} // namespace cgpui::grid_detail

#pragma once

#include "element_grid_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] bool percentage_baseline_limits(const GridPlacement& p, bool width);
[[nodiscard]] bool needs_baseline_limit_probe(const Contribution& item, const Axis& axis, bool width);
// A missing size means the subject must use its positional fallback.
[[nodiscard]] std::optional<float> resolve_baseline_extent(
    const Contribution& item, const Axis& axis, bool width, GridWritingMode mode);

} // namespace cgpui::grid_detail

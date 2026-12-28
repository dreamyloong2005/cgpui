#pragma once

namespace cgpui::maps::detail {

// Finite degrees to normalized world coordinates. East wraps horizontally
// to [0, 1); south increases downwards and clamps at the polar edges [0, 1].
[[nodiscard]] double mercator_x(double lon);
[[nodiscard]] double mercator_y(double lat);

} // namespace cgpui::maps::detail

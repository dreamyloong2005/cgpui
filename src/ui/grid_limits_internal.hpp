#pragma once

namespace cgpui::grid_detail {

// Grid §5.4: with no explicit tracks, -1 and +1 are the same line.
// Permit lines -10,000 through +10,000 on opposite sides of that origin.
// A subgrid can inherit the entire interval, including its implicit prefix.
constexpr int track_limit = 10'000 - 1;
constexpr int axis_limit = 2 * track_limit;

} // namespace cgpui::grid_detail

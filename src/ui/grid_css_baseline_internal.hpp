#pragma once

#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

// Returns none without consuming a non-baseline component.
[[nodiscard]] GridContentBaseline baseline_position(Cursor& in);

} // namespace cgpui::grid_css

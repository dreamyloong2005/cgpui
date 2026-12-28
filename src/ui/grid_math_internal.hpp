#pragma once

#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

[[nodiscard]] Track math_length(Cursor& in, bool negative = false);
[[nodiscard]] float px_per_unit(Cursor& in);

} // namespace cgpui::grid_css

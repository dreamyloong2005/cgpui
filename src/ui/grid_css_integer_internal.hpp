#pragma once

#include <optional>

namespace cgpui::grid_css {

class Cursor;

// For order, z-index, repeat counts, and named or numbered grid-line references.
[[nodiscard]] int clamped_integer(Cursor& in);
[[nodiscard]] std::optional<int> line_limit(Cursor& in);

} // namespace cgpui::grid_css

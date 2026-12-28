#pragma once

#include <string>

namespace cgpui::grid_css {

class Cursor;
enum class DisplayUse { cssom, grid_item };

// Grid §6.1 blockifies items, not arbitrary CSSOM queries (§7.2.6.1).
[[nodiscard]] std::string parse_display_value(Cursor& in, DisplayUse use);

} // namespace cgpui::grid_css

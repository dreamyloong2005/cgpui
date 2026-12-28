#pragma once

#include "cgpui/ui/grid_overflow.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace cgpui::grid_css {

class Cursor;
void overflow_property(std::string_view name, Cursor& in, std::optional<GridOverflowAxes>& axes);
[[nodiscard]] std::string overflow_text(std::optional<GridOverflowAxes> axes);

} // namespace cgpui::grid_css

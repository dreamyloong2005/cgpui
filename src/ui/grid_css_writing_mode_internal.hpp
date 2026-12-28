#pragma once

#include "cgpui/ui/grid_writing_mode.hpp"

#include <optional>
#include <string_view>

namespace cgpui::grid_css {

[[nodiscard]] std::optional<GridWritingMode> writing_mode_keyword(std::string_view text);
[[nodiscard]] std::string_view writing_mode_name(GridWritingMode mode);

} // namespace cgpui::grid_css

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace cgpui::grid_css {

// nullopt denotes a trash token; an empty cell denotes end of row.
[[nodiscard]] std::optional<std::string_view> next_area_cell(std::string_view& row);
[[nodiscard]] std::string area_row_text(std::string_view row);

} // namespace cgpui::grid_css

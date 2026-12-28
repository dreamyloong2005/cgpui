#pragma once

#include <string>
#include <string_view>

namespace cgpui::grid_css {

class Cursor;
[[nodiscard]] std::string_view break_longhand(std::string_view name);
[[nodiscard]] std::string expand_page_break(std::string_view name, Cursor& in);
[[nodiscard]] std::string page_break_value(std::string_view name, std::string value);

} // namespace cgpui::grid_css

#pragma once

#include "grid_math_steps_internal.hpp"

#include <string>
#include <string_view>

namespace cgpui::grid_css {

class Cursor;
[[nodiscard]] grid_detail::Step step_function(Cursor& in, std::string_view name);
[[nodiscard]] std::string step_text(grid_detail::Step op, std::string a, std::string b);

} // namespace cgpui::grid_css

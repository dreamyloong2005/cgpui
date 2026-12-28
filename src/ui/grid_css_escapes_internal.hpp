#pragma once

#include <string>
#include <string_view>

namespace cgpui::grid_css {

constexpr bool css_space(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f';
}

void consume_escape(std::string_view source, std::size_t& pos, std::string& out, bool quoted);

} // namespace cgpui::grid_css

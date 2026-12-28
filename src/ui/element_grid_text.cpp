#include "cgpui/ui/grid_text.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {

GridTextScope effective_scope(std::span<const GridTextScope> path) {
  GridTextScope result;
  for (const auto& scope : path) {
    if (scope.grid_container || scope.preceding_content) result = {};
    // A grid has no first formatted line of its own and does not
    // transmit the ancestor's pseudo-element to its first grid item.
    if (scope.grid_container) continue;
    if (scope.first_line) result.first_line = scope.first_line;
    if (scope.first_letter) result.first_letter = scope.first_letter;
    if (scope.first_line_color) result.first_line_color = scope.first_line_color;
    if (scope.first_letter_color) result.first_letter_color = scope.first_letter_color;
  }
  return result;
}

} // namespace

GridTextColors grid_text_first_colors(Color ordinary, std::span<const GridTextScope> path) {
  const auto scope = effective_scope(path);
  const auto line = scope.first_line_color.value_or(ordinary);
  return {line, scope.first_letter_color.value_or(line)};
}

Result<float> grid_text_first_height(float line_height, std::span<const GridTextScope> path) {
  const auto valid = [](float px) { return std::isfinite(px) && px >= 0; };
  if (!valid(line_height))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid line height"});
  for (const auto& scope : path) {
    if (!valid(scope.first_line.value_or(0)) || !valid(scope.first_letter.value_or(0)))
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid pseudo-element height"});
  }
  const auto scope = effective_scope(path);
  return std::max(scope.first_line.value_or(line_height), scope.first_letter.value_or(0));
}

std::string grid_anonymous_text(std::string_view text) {
  std::string collapsed;
  bool space = false;
  for (const char ch : text) {
    if (ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t' || ch == '\f') {
      space = !collapsed.empty();
      continue;
    }
    if (space) collapsed += ' ';
    collapsed += ch;
    space = false;
  }
  return collapsed;
}

} // namespace cgpui

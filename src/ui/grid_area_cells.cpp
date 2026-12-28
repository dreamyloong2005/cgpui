#include "grid_area_cells_internal.hpp"

#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {

// Grid §7.3 tokenizes the decoded string, not its CSS source. At this
// stage CSS Syntax §4.2 whitespace is exactly space, LF and tab.
std::optional<std::string_view> next_area_cell(std::string_view& row) {
  const auto first = row.find_first_not_of(" \n\t");
  if (first == row.npos) {
    row = {};
    return row;
  }
  row.remove_prefix(first);
  if (row.front() == '.') {
    const auto end = row.find_first_not_of('.');
    row.remove_prefix(end == row.npos ? row.size() : end);
    return ".";
  }
  std::size_t n = 0;
  for (unsigned char c : row) {
    if (!(c == '-' || c == '_' || c >= 128 || (c >= '0' && c <= '9') ||
          (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) break;
    ++n;
  }
  if (n == 0) return std::nullopt;
  const auto cell = row.substr(0, n);
  row.remove_prefix(n);
  return cell;
}

// §7.3.1 applies equally to specified and computed template strings.
std::string area_row_text(std::string_view row) {
  std::string result;
  auto remaining = row;
  while (!remaining.empty()) {
    const auto cell = next_area_cell(remaining);
    if (!cell) return escape(row, true); // Do not silently repair malformed typed input.
    if (cell->empty()) break;
    if (!result.empty()) result += ' ';
    result += *cell;
  }
  return escape(result, true);
}

} // namespace cgpui::grid_css

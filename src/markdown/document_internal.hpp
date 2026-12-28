#pragma once

#include "cgpui/markdown/document.hpp"

namespace cgpui::markdown::detail {

[[nodiscard]] std::optional<std::size_t> list_marker(std::string_view text);
// Exact row terminator. At EOF borrow the preceding break, defaulting to LF.
[[nodiscard]] std::string_view line_ending(const Document& doc, std::size_t row);

// Only a deeply indented item depends on the preceding block. Fences
// contain their closing line or consume the rest of the source.
// Advance row past the consumed physical lines, never past lookahead.
[[nodiscard]] Block scan_block(const Document& doc, std::size_t& row, bool follows_list);

[[nodiscard]] bool table_header(const Document& doc, std::size_t row);
// For structural commands with complete, newline-free physical lines.
[[nodiscard]] bool paragraph_line(std::string_view text);
[[nodiscard]] bool promotes_previous_row(const Document& doc, std::size_t row, std::string_view header);
// End including the line break, only if this line continues an open table.
[[nodiscard]] std::optional<std::size_t> table_row_end(const Document& doc, std::size_t row);
[[nodiscard]] bool nested_item(const Document& doc, std::size_t row);
[[nodiscard]] bool in_open_fence(const Document& doc);
[[nodiscard]] bool opens_fence(std::string_view text);

} // namespace cgpui::markdown::detail

#include "cgpui/ui/text_model.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"
#include "text_model_lines_internal.hpp"
#include "../core/text_breaks_internal.hpp"

#include <string_view>

namespace cgpui {
namespace {

// Both bytes of CRLF belong to the preceding line. Public offset queries
// may refer to either byte; navigation never targets the middle.
std::size_t line_position(std::string_view text, std::size_t at) {
  return detail::inside_crlf(text, at) ? at - 1 : at;
}

std::size_t at_column(std::string_view text, std::size_t start, std::size_t column) {
  while (column && start < text.size() && !detail::text_hard_break(text[start])) {
    start = detail::next_grapheme_boundary(text, start);
    --column;
  }
  return start;
}

} // namespace

std::size_t detail::text_edit_boundary(std::string_view text, std::size_t seam) {
  if (detail::can_restart_grapheme(text, seam)) return seam;
  if (detail::inside_crlf(text, seam)) return seam + 1;
  // Indicator parity and joiners depend on preceding text. Only the
  // current line is relevant, and the common ASCII case needs no scan.
  const auto previous = text.find_last_of("\r\n", seam - 1);
  std::size_t at = previous == text.npos ? 0 : previous + 1;
  while (at < seam) at = detail::next_grapheme_boundary(text, at);
  return at;
}

std::size_t TextModel::line_count() const {
  return line_index_at(text_.size()) + 1;
}

std::size_t TextModel::line_index_at(std::size_t offset) const {
  const auto end = line_position(text_, clamp_offset(offset));
  std::size_t index = 0;
  for (std::size_t i = 0; i < end; ++i) {
    if (detail::text_hard_break(text_[i]) && !detail::inside_crlf(text_, i)) ++index;
  }
  return index;
}

std::size_t TextModel::line_start_offset(std::size_t offset) const {
  return line_start_for_offset(offset);
}

std::size_t TextModel::line_end_offset(std::size_t offset) const {
  return line_end_for_offset(offset);
}

std::size_t TextModel::line_start_for_offset(std::size_t offset) const {
  const auto at = line_position(text_, clamp_offset(offset));
  if (!at) return 0;
  const auto previous = text_.find_last_of("\r\n", at - 1);
  return previous == std::string::npos ? 0 : previous + 1;
}

std::size_t TextModel::line_end_for_offset(std::size_t offset) const {
  const auto at = line_position(text_, clamp_offset(offset));
  const auto next = text_.find_first_of("\r\n", at);
  return next == std::string::npos ? text_.size() : next;
}

std::size_t TextModel::line_column_for_offset(std::size_t offset) const {
  const auto end = line_position(text_, clamp_offset(offset));
  std::size_t column = 0;
  for (auto i = line_start_for_offset(end); i < end; i = detail::next_grapheme_boundary(text_, i))
    ++column;
  return column;
}

std::size_t TextModel::previous_line_offset(std::size_t offset) const {
  const auto start = line_start_for_offset(offset);
  if (!start) return clamp_offset(offset);
  const auto column = preferred_line_column_ ? *preferred_line_column_ : line_column_for_offset(offset);
  return at_column(text_, line_start_for_offset(start - 1), column);
}

std::size_t TextModel::next_line_offset(std::size_t offset) const {
  const auto end = line_end_for_offset(offset);
  if (end == text_.size()) return clamp_offset(offset);
  const auto column = preferred_line_column_ ? *preferred_line_column_ : line_column_for_offset(offset);
  return at_column(text_, detail::next_grapheme_boundary(text_, end), column);
}

} // namespace cgpui

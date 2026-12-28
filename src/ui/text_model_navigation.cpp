#include "cgpui/ui/text_model.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"

#include <algorithm>

namespace cgpui {

TextSelectionRange TextModel::word_selection_range_at(
    std::size_t offset) const {
  std::size_t target = clamp_offset(offset);
  if (target >= text_.size()) {
    return TextSelectionRange{
        .start = target,
        .end = target,
        .collapsed = true,
    };
  }
  if (target > 0 && is_utf8_continuation(text_[target])) {
    target = previous_codepoint_boundary(target);
  }
  if (grapheme_at_is_word_separator(target)) {
    return TextSelectionRange{
        .start = target,
        .end = target,
        .collapsed = true,
    };
  }

  const std::size_t start = previous_word_boundary(target);
  const std::size_t end = next_word_boundary(target);
  return TextSelectionRange{
      .start = start,
      .end = end,
      .collapsed = start == end,
  };
}

TextSelectionRange TextModel::line_selection_range_at(
    std::size_t offset) const {
  const std::size_t target = clamp_offset(offset);
  const std::size_t start = line_start_for_offset(target);
  const std::size_t end = line_end_for_offset(target);
  return TextSelectionRange{
      .start = start,
      .end = end,
      .collapsed = start == end,
  };
}

bool TextModel::move_cursor_previous() {
  clear_edit_history_grouping();
  if (cursor_ == 0) {
    return false;
  }
  clear_preferred_line_column();
  cursor_ = previous_grapheme_boundary(cursor_);
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::move_cursor_next() {
  clear_edit_history_grouping();
  if (cursor_ >= text_.size()) {
    return false;
  }
  clear_preferred_line_column();
  cursor_ = next_grapheme_boundary(cursor_);
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::move_cursor_previous_word() {
  clear_edit_history_grouping();
  if (cursor_ == 0) {
    return false;
  }
  clear_preferred_line_column();
  const std::size_t previous = previous_word_boundary(cursor_);
  if (previous == cursor_) {
    return false;
  }
  cursor_ = previous;
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::move_cursor_next_word() {
  clear_edit_history_grouping();
  if (cursor_ >= text_.size()) {
    return false;
  }
  clear_preferred_line_column();
  const std::size_t next = next_word_boundary(cursor_);
  if (next == cursor_) {
    return false;
  }
  cursor_ = next;
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::move_cursor_line_start() {
  return move_cursor_to(line_start_for_offset(cursor_));
}

bool TextModel::move_cursor_line_end() {
  return move_cursor_to(line_end_for_offset(cursor_));
}

bool TextModel::move_cursor_previous_line() {
  clear_edit_history_grouping();
  (void)preferred_line_column_for_vertical_navigation();
  const std::size_t target = previous_line_offset(cursor_);
  if (target == cursor_) {
    return false;
  }
  cursor_ = target;
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::move_cursor_next_line() {
  clear_edit_history_grouping();
  (void)preferred_line_column_for_vertical_navigation();
  const std::size_t target = next_line_offset(cursor_);
  if (target == cursor_) {
    return false;
  }
  cursor_ = target;
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::is_utf8_continuation(char value) {
  return detail::is_utf8_continuation(value);
}

std::size_t TextModel::previous_codepoint_boundary(std::size_t offset) const {
  std::size_t index = offset - 1;
  while (index > 0 && is_utf8_continuation(text_[index])) {
    index -= 1;
  }
  return index;
}

std::size_t TextModel::next_codepoint_boundary(std::size_t offset) const {
  return detail::next_codepoint_boundary(text_, offset);
}

TextModel::DecodedCodepoint TextModel::codepoint_at(std::size_t offset) const {
  const auto codepoint = detail::decode_codepoint(text_, offset);
  return {.value = codepoint.value, .next = codepoint.next};
}

bool TextModel::is_combining_mark(std::uint32_t value) {
  return detail::is_combining_mark(value);
}

bool TextModel::is_variation_selector(std::uint32_t value) {
  return detail::is_variation_selector(value);
}

bool TextModel::is_regional_indicator(std::uint32_t value) {
  return detail::is_regional_indicator(value);
}

bool TextModel::is_zero_width_joiner(std::uint32_t value) {
  return detail::is_zero_width_joiner(value);
}

bool TextModel::is_unicode_space(std::uint32_t value) {
  return (value >= 0x0009U && value <= 0x000DU) || value == 0x0020U ||
      value == 0x0085U || value == 0x00A0U || value == 0x1680U ||
      (value >= 0x2000U && value <= 0x200AU) || value == 0x2028U ||
      value == 0x2029U || value == 0x202FU || value == 0x205FU ||
      value == 0x3000U;
}

bool TextModel::grapheme_at_is_word_separator(std::size_t offset) const {
  return offset >= text_.size() || is_unicode_space(codepoint_at(offset).value);
}

std::size_t TextModel::next_grapheme_boundary(std::size_t offset) const {
  return detail::next_grapheme_boundary(text_, offset);
}

std::size_t TextModel::previous_grapheme_boundary(std::size_t offset) const {
  std::size_t previous = 0;
  std::size_t next = 0;
  while (next < offset && next < text_.size()) {
    previous = next;
    next = next_grapheme_boundary(next);
    if (next <= previous) {
      break;
    }
  }
  return previous;
}

std::size_t TextModel::previous_word_boundary(std::size_t offset) const {
  std::size_t boundary = clamp_offset(offset);
  while (boundary > 0) {
    const std::size_t previous = previous_grapheme_boundary(boundary);
    if (!grapheme_at_is_word_separator(previous)) {
      break;
    }
    boundary = previous;
  }
  while (boundary > 0) {
    const std::size_t previous = previous_grapheme_boundary(boundary);
    if (grapheme_at_is_word_separator(previous)) {
      break;
    }
    boundary = previous;
  }
  return boundary;
}

std::size_t TextModel::next_word_boundary(std::size_t offset) const {
  std::size_t boundary = clamp_offset(offset);
  while (boundary < text_.size() && grapheme_at_is_word_separator(boundary)) {
    boundary = next_grapheme_boundary(boundary);
  }
  while (boundary < text_.size() && !grapheme_at_is_word_separator(boundary)) {
    boundary = next_grapheme_boundary(boundary);
  }
  return boundary;
}

} // namespace cgpui

#include "cgpui/ui/text_model.hpp"

#include <algorithm>

namespace cgpui {

TextSelectionRange TextModel::selection() const {
  const std::size_t start = std::min(selection_anchor_, selection_head_);
  const std::size_t end = std::max(selection_anchor_, selection_head_);
  return TextSelectionRange{
      .start = start,
      .end = end,
      .collapsed = start == end,
  };
}

std::string TextModel::selected_text() const {
  const TextSelectionRange range = selection();
  if (range.collapsed) {
    return {};
  }
  return text_.substr(range.start, range.end - range.start);
}

std::optional<TextCaretAffinity> TextModel::caret_affinity() const {
  // A draft has its own caret. Cancelling it without an edit reveals
  // the original side of the seam; a surrounding delete clears it.
  return has_composition_ ? std::nullopt : caret_affinity_;
}

void TextModel::set_selection(std::size_t anchor, std::size_t head) {
  clear_edit_history_grouping();
  clear_preferred_line_column();
  caret_affinity_.reset();
  selection_anchor_ = clamp_offset(anchor);
  selection_head_ = clamp_offset(head);
  cursor_ = selection_head_;
}

void TextModel::set_selection(
    std::size_t anchor, std::size_t head, TextCaretAffinity affinity) {
  set_selection(anchor, head);
  if (affinity == TextCaretAffinity::downstream || affinity == TextCaretAffinity::upstream)
    caret_affinity_ = affinity;
}

void TextModel::clear_selection() {
  clear_edit_history_grouping();
  clear_preferred_line_column();
  collapse_selection_to_cursor();
}

bool TextModel::extend_selection_to(std::size_t offset, bool vertical) {
  clear_edit_history_grouping();
  if (!vertical) clear_preferred_line_column();
  if (selection().collapsed) {
    selection_anchor_ = cursor_;
  }
  const std::size_t target = clamp_offset(offset);
  if (target == cursor_) {
    return false;
  }
  caret_affinity_.reset();
  cursor_ = target;
  selection_head_ = cursor_;
  return true;
}

bool TextModel::erase_selection_if_needed() {
  const TextSelectionRange range = selection();
  if (range.collapsed) {
    return false;
  }
  text_.erase(range.start, range.end - range.start);
  cursor_ = range.start;
  collapse_selection_to_cursor();
  return true;
}

bool TextModel::extend_selection_previous() {
  return extend_selection_to(previous_grapheme_boundary(cursor_));
}

bool TextModel::extend_selection_next() {
  return extend_selection_to(next_grapheme_boundary(cursor_));
}

bool TextModel::extend_selection_previous_word() {
  return extend_selection_to(previous_word_boundary(cursor_));
}

bool TextModel::extend_selection_next_word() {
  return extend_selection_to(next_word_boundary(cursor_));
}

bool TextModel::extend_selection_line_start() {
  return extend_selection_to(line_start_for_offset(cursor_));
}

bool TextModel::extend_selection_line_end() {
  return extend_selection_to(line_end_for_offset(cursor_));
}

bool TextModel::extend_selection_previous_line() {
  (void)preferred_line_column_for_vertical_navigation();
  return extend_selection_to(previous_line_offset(cursor_), true);
}

bool TextModel::extend_selection_next_line() {
  (void)preferred_line_column_for_vertical_navigation();
  return extend_selection_to(next_line_offset(cursor_), true);
}

} // namespace cgpui

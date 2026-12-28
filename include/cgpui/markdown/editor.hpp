#pragma once

#include "cgpui/markdown/document.hpp"
#include "cgpui/markdown/table.hpp"

#include <memory>

namespace cgpui::markdown {

// Both projections edit this source. Offsets are UTF-8 bytes, not display
// columns. Movement follows TextModel graphemes, treating CRLF as one break.
class Editor {
 public:
  Editor();
  ~Editor();
  // Success clears history and places the caret at byte zero.
  [[nodiscard]] bool reset(std::string_view utf8);
  [[nodiscard]] const Document& document() const;
  // Changes on reset and edits (including undo/redo), not selection.
  [[nodiscard]] std::uint64_t revision() const;
  [[nodiscard]] std::size_t anchor() const;
  [[nodiscard]] std::size_t head() const;
  [[nodiscard]] bool select(std::size_t anchor, std::size_t head);
  // direction is -1 or +1. Without extend, a selection first collapses.
  [[nodiscard]] bool move(int direction, bool extend = false);
  [[nodiscard]] bool replace(std::string_view utf8);
  [[nodiscard]] bool backspace();
  [[nodiscard]] bool erase_forward();
  // Preview: move and edit by visible grapheme within a projected body.
  [[nodiscard]] bool move_visible(int direction, bool extend = false);
  [[nodiscard]] bool erase_visible(int direction);
  [[nodiscard]] bool replace_visible(std::string_view utf8);
  [[nodiscard]] bool break_visible();
  // *, **, _, __, ~~: 64 KiB/line, 16 MiB/batch or 1 MiB/rectangle. Backticks: one linear line only.
  [[nodiscard]] bool toggle_marker(std::string_view marker);
  // Fence the touched lines, or unwrap their common closed code block.
  [[nodiscard]] bool toggle_code_fence();
  // Set touched paragraphs/headings to ATX 1..6 or plain text (0).
  [[nodiscard]] bool set_heading(unsigned level);
  // Advance from the first nonblank row's level, wrapping 6 to 0.
  [[nodiscard]] bool cycle_heading();
  // Collapsed caret: break after all heading syntax or exit an empty title.
  [[nodiscard]] bool finish_heading();
  // Split a list item/quote or exit an empty item. False allows a plain break.
  [[nodiscard]] bool continue_block();
  // At the start of the content, remove the item's prefix or one quote.
  [[nodiscard]] bool remove_block_prefix();
  // One transaction on all touched rows. +/-1 adds/removes one level.
  [[nodiscard]] bool indent_list(int direction);
  [[nodiscard]] bool quote_lines(int direction);
  [[nodiscard]] bool toggle_task();
  // Insert a blank row after the head's row (never before the delimiter).
  [[nodiscard]] bool insert_table_row();
  [[nodiscard]] std::optional<TableCell> table_cell() const;
  [[nodiscard]] bool select_table_cell();
  [[nodiscard]] bool move_table_cell(int direction);
  // Extend by byte or cardinal step; select() restores linear editing.
  [[nodiscard]] std::optional<TableRange> table_range() const;
  [[nodiscard]] bool select_table_range(std::size_t target);
  [[nodiscard]] bool extend_table_range(int rows, int columns);
  // Raw TSV: same size, broadcast one value, or paste at cell. Never grow.
  [[nodiscard]] std::optional<std::string> copy_table_range() const;
  [[nodiscard]] bool paste_table_range(std::string_view tsv);
  [[nodiscard]] bool clear_table_range();
  // Column edits require a rectangle, >=1 column and <=16 MiB before and after.
  [[nodiscard]] bool remove_table_row();
  [[nodiscard]] bool insert_table_column();
  [[nodiscard]] bool remove_table_column();
  // Change only delimiter colons. Preserve selection; no change returns false.
  [[nodiscard]] std::optional<TableAlignment> table_alignment() const;
  [[nodiscard]] bool set_table_alignment(TableAlignment alignment);
  // Literal, case-sensitive. Wrap once; never split graphemes or CRLF.
  [[nodiscard]] bool find(std::string_view needle);
  [[nodiscard]] bool find_previous(std::string_view needle);
  // Replace only an exact, nonempty selection, in either direction.
  [[nodiscard]] bool replace_match(std::string_view needle, std::string_view replacement);
  // One undo step; zero on no change or either match span over 16 MiB.
  [[nodiscard]] std::size_t replace_all(std::string_view needle, std::string_view replacement);
  [[nodiscard]] bool can_undo() const;
  [[nodiscard]] bool can_redo() const;
  [[nodiscard]] bool undo();
  [[nodiscard]] bool redo();
  [[nodiscard]] std::size_t history_bytes() const; // Removed + inserted bytes across undo and redo.
 private:
  bool continue_at(std::size_t at);
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::markdown

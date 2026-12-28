#pragma once

#include "cgpui/markdown/editor.hpp"
#include "line_window_internal.hpp"

namespace cgpui::markdown {

struct Editor::State {
  static constexpr std::size_t batch_bytes = 16 * 1024 * 1024;
  struct Selection {
    std::size_t anchor, head;
    std::optional<TableRange> range{};
  };
  enum class Splice { text, checked_table };
  struct Edit {
    std::size_t begin;
    std::string removed, inserted;
    Selection before, after;
    Splice splice;
  };
  Document document;
  std::uint64_t revision = 0;
  Selection selection{};
  std::vector<Edit> history;
  std::size_t applied = 0;

  // Cache a window of grapheme offsets, not its text or a second
  // document. Invalidate on every successful mutation, including replay.
  std::vector<std::size_t> boundaries;
  detail::LineCheckpoints checkpoints;
  void source_changed();
  void index_line(std::size_t pos, int direction = 0);
  std::size_t snap(std::size_t pos);
  std::size_t step(int direction);
  bool select_range(TableRange range);
  bool apply(const Edit& edit, bool inverse);
  bool commit(std::size_t begin, std::size_t end, std::string_view text, Selection after,
              Splice splice = Splice::text);
  enum class LineEdit { indent, outdent, quote, unquote, task };
  bool change_lines(LineEdit action);
  bool change_inline_lines(std::size_t left, std::size_t right, std::string_view marker);
  bool change_table_format(TableRange range, std::string_view marker);
  bool change_heading(std::optional<unsigned> level);
  bool change_column(const TableCell& cell, bool insert);
};

} // namespace cgpui::markdown

#include "editor_internal.hpp"
#include "document_internal.hpp"
#include "heading_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {
using Text = std::string_view;
constexpr Text marks = "###### ";

// Removing a heading must not expose a fence, quote, list, another
// heading, or a table that consumes rows outside the selection. Check
// both old neighbours and the preceding *rewritten* heading.
bool plain(const Document& doc, std::size_t row, Text line, std::size_t& previous_columns) {
  const auto start = doc.line_start(row);
  if (line.empty() && start && doc.source()[start - 1] == '\r' &&
      doc.source().substr(start + doc.line(row).size()).starts_with('\n')) return false;
  if (line.find_first_not_of(" \t") != Text::npos && !detail::paragraph_line(line)) return false;
  const auto columns = detail::table_columns(line);
  if (columns && ((start && doc.block_at(start - 1)->kind == BlockKind::table) ||
                  detail::promotes_previous_row(doc, row, line) ||
                  (previous_columns && detail::table_columns(line, true) == previous_columns) ||
                  detail::table_columns(doc.line(row + 1), true) == columns)) return false;
  previous_columns = columns;
  return true;
}
} // namespace

bool Editor::State::change_heading(std::optional<unsigned> level) {
  if (selection.range || (level && *level > 6)) return false;
  const auto [left, right] = std::minmax(selection.anchor, selection.head);
  const auto first = document.line_at(left);
  const auto last = document.line_at(right - (right > left));
  const auto begin = document.line_start(first);
  const auto end = document.line_start(last) + document.line(last).size();
  if (end - begin > batch_bytes) return false;
  const auto source = document.source();
  auto after = selection;
  std::string result;
  auto cursor = begin;
  // Walk the original offsets in order. Endpoints inside removed syntax
  // collapse to the seam; a new prefix goes before the selected content.
  const auto splice = [&](std::size_t at, std::size_t stop, Text insert) {
    const auto gap = at - cursor;
    if (gap > batch_bytes - result.size() || insert.size() > batch_bytes - result.size() - gap)
      return false;
    result.append(source.substr(cursor, gap)).append(insert);
    cursor = stop;
    const auto map = [&](std::size_t old, std::size_t& pos) {
      if (old >= stop) pos = begin + result.size() + (old - stop);
      else if (old >= at) pos = begin + result.size() - insert.size() + std::min(old - at, insert.size());
    };
    map(selection.anchor, after.anchor);
    map(selection.head, after.head);
    return true;
  };
  std::size_t previous_columns = 0;
  for (auto row = first; row <= last; ++row) {
    const auto start = document.line_start(row);
    const auto block = document.block_at(start);
    const auto kind = block ? block->kind : BlockKind::blank;
    if ((kind != BlockKind::paragraph && kind != BlockKind::heading && kind != BlockKind::blank) ||
        (!block && detail::in_open_fence(document))) return false;
    const auto line = document.line(row);
    const bool title = kind == BlockKind::heading;
    const auto parts = title ? detail::heading_parts(line) : detail::Heading{};
    if (kind == BlockKind::blank && left != right) {
      previous_columns = 0;
      continue;
    }
    if (!level) level = static_cast<unsigned>((parts.level + 1) % 7);
    if (*level == parts.level) {
      previous_columns = 0;
      continue;
    }
    if (!title) {
      const auto indent = std::min(line.find_first_not_of(' '), line.size());
      if (indent > 3 || line.substr(indent).starts_with('\t') ||
          detail::has_closing_hashes(line.substr(indent))) return false;
      if (!splice(start + indent, start + indent, marks.substr(6 - *level))) return false;
    } else if (*level) {
      const auto at = start + parts.marker;
      if (!splice(at, at + parts.level, marks.substr(0, *level))) return false;
    } else {
      const auto offset = result.size() + (start - cursor);
      if (!splice(start + parts.marker, start + parts.begin, {}) ||
          !splice(start + parts.end, start + parts.close, {}) ||
          !splice(start + line.size(), start + line.size(), {})) return false;
      if (!plain(document, row, Text(result).substr(offset), previous_columns)) return false;
    }
  }
  // Budget the untouched tail too, but don't copy a long final line
  // just to discard it in commit's suffix comparison.
  if ((cursor == begin && result.empty()) || end - cursor > batch_bytes - result.size()) return false;
  return commit(begin, cursor, result, after);
}

bool Editor::set_heading(unsigned level) { return state_->change_heading(level); }
bool Editor::cycle_heading() { return state_->change_heading(std::nullopt); }

bool Editor::finish_heading() {
  if (anchor() != head() || state_->selection.range) return false;
  const auto& doc = document();
  const auto row = doc.line_at(head());
  const auto start = doc.line_start(row);
  const auto block = doc.block_at(start);
  if (!block || block->kind != BlockKind::heading) return false;
  const auto line = doc.line(row);
  const auto parts = detail::heading_parts(line);
  if (parts.begin == parts.end) return set_heading(0);
  const auto at = start + line.size();
  const auto ending = detail::line_ending(doc, row);
  const auto caret = at + ending.size();
  return state_->commit(at, at, ending, {caret, caret});
}

} // namespace cgpui::markdown

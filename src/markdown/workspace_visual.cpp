#include "workspace_internal.hpp"
#include "editor_visible_internal.hpp"
#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <algorithm>

namespace cgpui::markdown {

// A key can arrive after an edit, before the next frame, or while the
// caret is offscreen. Do not use a stale projection or lay out a table
// just to enter the neighbouring field.
const Workspace::State::Row& Workspace::State::navigation_row(std::size_t line, Row& scratch) {
  const auto& doc = editor.document();
  const auto at = doc.line_start(line);
  const auto block = doc.block_at(at).value_or(Block{0, BlockKind::blank, at, at});
  if (line >= cached_top && line - cached_top < rows.size()) {
    const auto& row = rows[line - cached_top];
    if (row.offset == at && row.id == block.id && row.local == at - block.begin) return row;
  }
  scratch = project_row(line, block, nullptr);
  if (rich && !scratch.preview.cells.empty())
    scratch.cells = detail::measure_cells(scratch.preview, theme, scale, measured_cells);
  return scratch;
}

bool Workspace::State::select_visual(std::size_t at, TextCaretAffinity affinity, bool extend) {
  if (!editor.select(extend ? editor.anchor() : at, at)) return false;
  visual.remember(editor, rich, affinity);
  return true;
}

bool Workspace::State::try_visual_stop(const detail::VisualField& field, TextVisualCaret stop, bool extend) {
  const auto byte = field.source(stop);
  if (!byte) return false;
  // Reversing a Shift gesture must not select an invisible delimiter.
  const auto anchor = editor.anchor();
  if (extend && field.contains(anchor) && stop.byte_offset == field.display(anchor))
    return select_visual(anchor, stop.affinity, true);
  return select_visual(*byte, stop.affinity, extend);
}

// nullopt delegates to the editor's logical path. false is a real visual
// edge: a logical move there would turn back into the same RTL segment.
std::optional<bool> Workspace::State::move_visual(bool right, bool extend) {
  const auto& doc = editor.document();
  const auto head = editor.head();
  const auto anchor = editor.anchor();
  const auto line = doc.line_at(head);
  if (editor.table_range()) return {};
  if (doc.line(line).size() > detail::line_budget) return move_wide(line, right, extend);
  Row current;
  const auto& row = navigation_row(line, current);
  // Expanding a list marker or falling back from a wide table can also
  // make a short source row literal. Both panes then navigate raw bytes.
  if (row.literal) return move_wide(line, right, extend);
  if (rich && row.preview.rule) return {};
  const detail::VisualField field{row, rich, rich ? row.column(head) : 0};
  const TextVisualCaret from{field.display(head), visual.affinity(editor, rich)};
  if (!extend && head != anchor) {
    if (!field.reordered() || !field.contains(anchor)) return {};
    const auto measured = field.measure(theme, scale);
    const auto end = measured.grapheme_columns.size();
    const auto [a, b] = std::minmax({field.display(anchor), from.byte_offset});
    // The outer ink edge may split a Markdown grapheme. Walk inward,
    // never into a neighbouring unselected span or across a line break.
    auto stop = text_visual_selection_edge(measured, 0, end, a, b, right);
    while (stop && a <= stop->byte_offset && stop->byte_offset <= b) {
      if (try_visual_stop(field, *stop, false)) return true;
      stop = text_visual_step(measured, 0, end, *stop, !right);
    }
    return {};
  }

  if (field.reordered()) {
    const auto measured = field.measure(theme, scale);
    const auto end = measured.grapheme_columns.size();
    // F6 can project a raw stop between a letter and a combining mark.
    // Let visible editing resolve that scalar, not a cross-line move.
    if (from.byte_offset != field.text().size() && !std::ranges::binary_search(
          measured.grapheme_columns, from.byte_offset, {}, &TextGraphemeColumn::byte_start)) return {};
    auto stop = from;
    while (auto next = text_visual_step(measured, 0, end, stop, right)) {
      if (try_visual_stop(field, *next, extend)) return true;
      stop = *next;
    }
  } else if (from.byte_offset != (right ? field.text().size() : 0)) {
    return {}; // Pure LTR interior: no extra measurement or inline parsing.
  }

  // Rows and table columns are laid out left to right. Cross a hard break
  // (including CRLF) or a field boundary at the facing *visual* edge.
  auto column = field.column;
  if (field.table() && (right ? column + 1 < row.cells.size() : column > 0)) {
    column = right ? column + 1 : column - 1;
    return enter_visual({row, rich, column}, right, extend, field.reordered());
  }
  return cross_visual(line, right, extend, field.reordered());
}

std::optional<bool> Workspace::State::cross_visual(std::size_t line, bool right, bool extend, bool reordered) {
  const auto& doc = editor.document();
  do {
    if (right ? line + 1 >= doc.line_count() : !line)
      return reordered ? std::optional<bool>{false} : std::nullopt;
    line = right ? line + 1 : line - 1;
  } while (rich && detail::visible_rule(doc, line));
  if (doc.line(line).size() > detail::line_budget) return enter_wide(line, right, extend, reordered);
  Row scratch;
  const auto& row = navigation_row(line, scratch);
  if (row.literal) return enter_wide(line, right, extend, reordered);
  const auto column = !right && rich && !row.cells.empty() ? row.cells.size() - 1 : 0;
  return enter_visual({row, rich, column}, right, extend, reordered);
}

std::optional<bool> Workspace::State::enter_visual(
    const detail::VisualField& target, bool right, bool extend, bool reordered) {
  if (!reordered && !target.reordered()) return {};
  if (target.text().empty()) return try_visual_stop(target, {}, extend);
  const auto measured = target.measure(theme, scale);
  const auto end = measured.grapheme_columns.size();
  auto stop = text_visual_line_edge(measured, 0, end, !right);
  while (stop) {
    if (try_visual_stop(target, *stop, extend)) return true;
    stop = text_visual_step(measured, 0, end, *stop, right);
  }
  return false;
}

} // namespace cgpui::markdown

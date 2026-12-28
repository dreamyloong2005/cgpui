#include "workspace_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

void Workspace::State::place_table(std::size_t index) {
  const auto& row = rows[index];
  const auto& preview = row.preview;
  active_column = row.column(editor.head());
  const auto col = active_column;
  const auto& column = row.table->columns[col];
  const auto& cell = preview.cells[col];
  const auto a = row.in_cell(col, row.display(editor.anchor(), !preview.rule));
  const auto b = row.in_cell(col, row.display(editor.head(), !preview.rule));
  const auto begin = preview.bytes[cell.begin];
  const auto available = panes[true].size.width - 2 * inset;
  scroll[true] = std::clamp(scroll[true], 0.0F, std::max(0.0F, row.width[true] - available));
  const auto line = line_rect(index, true);
  if (preview.rule && !preedit) {
    const auto x = column.left + column.padding + column.width * b / (cell.right - begin);
    caret = Rect{{line.origin.x + x, line.origin.y}, {1, row.size + 4}};
  } else if (preedit) {
    const auto text = preview.rule ? std::string_view(row.raw).substr(begin, cell.right - begin)
                                   : detail::cell_text(preview, col);
    make_draft(row, text, a, b);
    draft_bounds = column.text_rect(line, draft->width());
    caret = draft->caret_rect(draft_bounds.origin);
    // A long composition pans inside its column; committing, not typing
    // the draft, is what resizes the table and invalidates its block.
    const auto limit = line.origin.x + column.end() - column.padding;
    const auto shift = std::max(0.0F, caret->origin.x - limit);
    draft_bounds.origin.x -= shift;
    caret->origin.x -= shift;
  } else {
    const auto& layout = row.cells[col];
    const auto text = detail::cell_text(preview, col);
    const auto measured = measure_rich_text(text, layout.runs, theme.font, row.size, scale);
    draft_bounds = column.text_rect(line, layout.width);
    caret = line_caret(draft_bounds, measured, b, visual.affinity(editor, rich));
  }
  const auto left = panes[true].origin.x + inset;
  const auto right = left + available - 4;
  const auto x = caret->origin.x;
  const auto change = x - std::clamp(x, left, right);
  scroll[true] += change;
  caret->origin.x -= change;
  draft_bounds.origin.x -= change;
}

void Workspace::State::paint_table(PaintList& list, const WorkbenchTheme& t, std::size_t index,
                                   bool focus, bool current) {
  const auto& row = rows[index];
  const auto& preview = row.preview;
  const auto line = line_rect(index, true);
  const auto start = row.display(editor.anchor(), !preview.rule);
  const auto end = row.display(editor.head(), !preview.rule);
  const auto ink = focus ? t.selection : t.selection_inactive;
  const auto range = editor.table_range();
  for (std::size_t i = 0; i < row.cells.size(); ++i) {
    const auto& column = row.table->columns[i];
    const auto slot = column.slot(line);
    if (i) list.fill_rect({{slot.origin.x, slot.origin.y - 3}, {1, pitch}}, t.divider);
    const auto a = row.in_cell(i, start);
    const auto b = row.in_cell(i, end);
    const bool editing = focus && current && i == active_column;
    if (editing && preedit && draft) {
      list.push_clip(slot);
      draft->paint(list, draft_bounds, t.text);
      list.pop_clip();
      continue;
    }
    if (preview.rule) {
      const auto x = slot.origin.x + column.padding;
      if (a != b) {
        const auto& cell = preview.cells[i];
        const auto unit = column.width / (cell.right - preview.bytes[cell.begin]);
        const auto first = std::min(a, b), last = std::max(a, b);
        list.fill_text_selection({{x + first * unit, slot.origin.y}, {(last - first) * unit, row.size + 4}},
                                 ink, {first, last, false}, row.size);
      }
      list.fill_rect({{x, slot.origin.y + 9}, {column.width, 1}}, t.text_muted);
    } else {
      const auto& cell = row.cells[i];
      const auto rect = column.text_rect(line, cell.width);
      const auto text = detail::cell_text(preview, i);
      if (range) {
        if (range->contains(top + index, i)) {
          // Fill the slot rather than its glyph bounds: a selected empty
          // cell must remain visible before and after clearing the range.
          list.fill_text_selection({{slot.origin.x + 1, slot.origin.y - 2},
                                    {slot.size.width - 2, pitch - 2}},
                                   ink, {0, text.size(), false}, row.size);
        }
      } else paint_selection(list, rect, text, row.size, a, b, ink, cell.runs);
      if (!text.empty()) list.fill_rich_text(rect, t.text, text, cell.runs, {}, t.font, row.size);
    }
    if (editing && caret) list.fill_text_caret(*caret, t.accent, b, row.size);
  }
}

} // namespace cgpui::markdown

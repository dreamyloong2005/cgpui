#include "workspace_internal.hpp"
#include "line_window_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {

bool large_table(const Block& block, std::size_t first, std::size_t last) {
  return last - first >= 128 || block.end - block.begin > 64 * 1024;
}

// Short tables keep exact whole-table widths. For a large block, seed
// only a bounded header; visiting a wider body cell can grow its column.
// The rule encodes alignment and is parsed once, never shaped as text.
std::shared_ptr<detail::TableLayout> seed_table(const Document& doc, std::size_t begin, std::size_t end,
                                                TableSizing policy, const WorkbenchTheme& theme,
                                                DpiScale scale, std::size_t& measured) {
  const auto block = *doc.block_at(doc.line_start(begin));
  const auto first = doc.line_at(block.begin);
  const auto last = doc.line_at(block.end - 1);
  auto table = std::make_shared<detail::TableLayout>(doc.line(first + 1));
  if (policy == TableSizing::adaptive && large_table(block, first, last)) {
    const auto header = doc.line(first);
    if (first < begin && header.size() <= detail::line_budget && table->columns.size() <= 128)
      table->include(header, theme, scale, measured);
  } else {
    for (auto line = first; line <= last; ++line) {
      if (line == first + 1 || (line >= begin && line < end)) continue;
      if (doc.line(line).size() <= detail::line_budget)
        table->include(doc.line(line), theme, scale, measured);
    }
  }
  return table;
}

} // namespace

void Workspace::set_table_sizing(TableSizing policy) {
  if (state_->table_sizing == policy) return;
  state_->table_sizing = policy;
  state_->rows.clear();
}

void Workspace::State::reuse_table_page(std::size_t count) {
  // Retag only a single-table page. Never take a row which a neighbouring
  // unchanged table could still need by ID. A reset starts with a cold page.
  if (!count || rows.empty() || rows.front().id != rows.back().id ||
      (!editor.can_undo() && !editor.can_redo())) return;
  const auto& doc = editor.document();
  const auto block = doc.block_at(doc.line_start(top));
  if (!block || block->kind != BlockKind::table || block->id == rows.front().id ||
      doc.line_start(top + count - 1) >= block->end) return;
  const auto first = doc.line_at(block->begin);
  if (!large_table(*block, first, doc.line_at(block->end - 1)) ||
      doc.line(first + 1).size() > detail::line_budget) return;

  for (auto line = top; line < top + count; ++line) {
    const auto raw = doc.line(line);
    if (raw.size() > detail::line_budget) continue;
    const auto reuse = [&](std::size_t old) {
      if (old < cached_top || old - cached_top >= rows.size()) return false;
      auto& row = rows[old - cached_top];
      if (row.cells.empty() || !row.table || row.raw != raw || (row.local == 0) != (line == first) ||
          row.preview.rule != (line == first + 1)) return false;
      // Retain only local byte maps, glyph advances and style runs.
      // Detaching the layout also marks this row as already taken.
      row.table.reset();
      row.id = block->id;
      row.local = doc.line_start(line) - block->begin;
      return true;
    };
    // Try the unchanged prefix, then the shifted suffix. These positions
    // are hints only: multiple edits can occur between two layouts.
    if (reuse(line)) continue;
    const auto from_end = doc.line_count() - line;
    if (cached_lines != doc.line_count() && from_end <= cached_lines)
      reuse(cached_lines - from_end);
  }
}

void Workspace::State::layout_tables(const std::vector<Row>& previous) {
  const auto& doc = editor.document();
  measured_cells = 0;
  for (std::size_t i = 0; i < rows.size();) {
    if (rows[i].preview.cells.empty() && !rows[i].literal) {
      ++i;
      continue;
    }
    const auto id = rows[i].id;
    const auto begin = i;
    bool has_cells = false;
    std::shared_ptr<detail::TableLayout> layout;
    while (i < rows.size() && rows[i].id == id) {
      auto& row = rows[i++];
      if (row.table) layout = row.table;
      if (row.preview.cells.empty()) continue;
      has_cells = true;
      if (row.cells.empty()) row.cells = detail::measure_cells(row.preview, theme, scale, measured_cells);
    }
    // Even a jump with no rows in common can stay inside the same block.
    if (!layout) {
      const auto old = std::ranges::find_if(previous, [id](const Row& row) {
        return row.id == id && row.table;
      });
      if (old != previous.end()) layout = old->table;
    }
    // A page of literal source windows can carry an existing layout, but
    // must not seed one (the rule itself may exceed the text budget).
    if (!layout && !has_cells) continue;
    bool changed = !layout;
    if (!layout) layout = seed_table(doc, top + begin, top + i, table_sizing, theme, scale, measured_cells);
    // Resolve every new width before updating *any* cached row. Painting,
    // hit testing and caret placement must use the same column positions.
    for (auto n = begin; n < i; ++n)
      if (!rows[n].cells.empty() && !rows[n].table) changed |= layout->include(rows[n].cells);
    if (changed) layout->finish();
    for (auto n = begin; n < i; ++n) {
      rows[n].table = layout;
      if (!rows[n].cells.empty()) rows[n].width[true] = layout->columns.back().end();
    }
  }
}

TextVisualCaret Workspace::State::hit_table(std::size_t index, Point p) const {
  const auto& row = rows[index];
  const auto& columns = row.table->columns;
  const auto line = line_rect(index, true);
  std::size_t col = 0;
  while (col + 1 < row.cells.size() && p.x >= line.origin.x + columns[col].end()) ++col;
  const auto& cell = row.preview.cells[col];
  const auto& column = columns[col];
  if (row.preview.rule) {
    const auto begin = row.preview.bytes[cell.begin];
    const auto x = (p.x - line.origin.x - column.left - column.padding) / column.width;
    const auto pos = std::clamp(x, 0.0F, 1.0F) * (cell.right - begin);
    return {row.offset + begin + static_cast<std::size_t>(pos + 0.5F)};
  }
  const auto bounds = column.text_rect(line, row.cells[col].width);
  const auto text = detail::cell_text(row.preview, col);
  const auto run = measure_rich_text(text, row.cells[col].runs, theme.font, row.size, scale);
  const auto hit = line_hit(bounds, run, p);
  return {detail::VisualField{row, true, col}.pointer_source(run, hit), hit.affinity};
}

} // namespace cgpui::markdown

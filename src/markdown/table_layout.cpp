#include "table_layout_internal.hpp"
#include "table_internal.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
namespace {
float advance(std::string_view text, std::span<const RichTextRun> runs,
              const WorkbenchTheme& theme, DpiScale scale) {
  return text.empty() ? 0 : measure_rich_text(text, runs, theme.font, 14, scale).logical_size.width;
}
} // namespace

float TableColumn::end() const { return left + width + 2 * padding; }

Rect TableColumn::slot(Rect line) const {
  return {{line.origin.x + left, line.origin.y}, {width + 2 * padding, line.size.height}};
}

Rect TableColumn::text_rect(Rect line, float advance) const {
  const float slack = std::max(0.0F, width - advance);
  const float shift = alignment == TableAlignment::right ? slack :
                      alignment == TableAlignment::center ? slack / 2 : 0;
  return {{line.origin.x + left + padding + shift, line.origin.y}, {advance + 4, line.size.height}};
}

TableLayout::TableLayout(std::string_view rule) {
  TableRow row(rule);
  while (const auto field = row.next()) {
    const auto [start, stop] = field->content(rule);
    columns.emplace_back().alignment = alignment_of(rule.substr(start, stop - start));
  }
}

bool TableLayout::include(std::span<const CellLayout> cells) {
  bool changed = columns.size() < cells.size();
  if (changed) columns.resize(cells.size());
  for (std::size_t i = 0; i < cells.size(); ++i) {
    if (cells[i].width <= columns[i].width) continue;
    columns[i].width = cells[i].width;
    changed = true;
  }
  return changed;
}

void TableLayout::include(std::string_view raw, const WorkbenchTheme& theme, DpiScale scale,
                          std::size_t& measured) {
  TableRow row(raw);
  std::size_t n = 0;
  while (const auto field = row.next()) {
    if (n == columns.size()) columns.emplace_back();
    const auto [start, stop] = field->content(raw);
    const auto label = table_label(raw.substr(start, stop - start), theme);
    auto& column = columns[n++];
    column.width = std::max(column.width, advance(label.text, label.runs, theme, scale));
  }
  measured += n;
}

void TableLayout::finish() {
  float x = 0;
  for (auto& column : columns) {
    column.left = x;
    x = column.end();
  }
}

std::string_view cell_text(const Preview& row, std::size_t i) {
  const auto& cell = row.cells[i];
  return std::string_view(row.text).substr(cell.begin, cell.end - cell.begin);
}

std::vector<CellLayout> measure_cells(const Preview& row, const WorkbenchTheme& theme,
                                      DpiScale scale, std::size_t& measured) {
  std::vector<CellLayout> cells(row.cells.size());
  if (row.rule) return cells;
  measured += cells.size();
  // Styles can span a separator when adjacent colors happen to match.
  // Split and rebase once, in display order, before measuring or painting.
  auto run = row.runs.begin();
  for (std::size_t i = 0; i < cells.size(); ++i) {
    auto& layout = cells[i];
    const auto& cell = row.cells[i];
    if (cell.begin == cell.end) continue;
    while (run != row.runs.end() && run->byte_end <= cell.begin) ++run;
    while (run != row.runs.end() && run->byte_start < cell.end) {
      layout.runs.push_back({std::max(run->byte_start, cell.begin) - cell.begin,
                             std::min(run->byte_end, cell.end) - cell.begin, run->attributes});
      if (run->byte_end > cell.end) break;
      ++run;
    }
    const auto line = measure_rich_text(cell_text(row, i), layout.runs, theme.font, 14, scale);
    layout.width = line.logical_size.width;
    layout.bidi = reordered(line);
  }
  return cells;
}

} // namespace cgpui::markdown::detail

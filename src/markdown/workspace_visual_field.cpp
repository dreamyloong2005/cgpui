#include "workspace_visual_internal.hpp"
#include "line_window_internal.hpp"

namespace cgpui::markdown::detail {

bool WorkspaceCaret::matches(const Editor& editor, bool preview) const {
  return revision == editor.revision() && rich == preview && head == editor.head() &&
         anchor == editor.anchor() && !editor.table_range();
}

TextCaretAffinity WorkspaceCaret::affinity(const Editor& editor, bool preview) const {
  return matches(editor, preview) ? end : TextCaretAffinity::downstream;
}

void WorkspaceCaret::remember(const Editor& editor, bool preview, TextCaretAffinity value) {
  *this = {editor.revision(), editor.anchor(), editor.head(), preview, value};
}

bool VisualField::table() const { return rich && !row.cells.empty(); }

bool VisualField::contains(std::size_t position) const {
  return position >= row.offset && position <= row.offset + row.raw.size() &&
         (!table() || row.column(position) == column);
}

bool VisualField::reordered() const {
  return table() ? row.cells[column].bidi : row.bidi[rich];
}

std::string_view VisualField::text() const {
  return table() ? cell_text(row.preview, column) : row.text(rich);
}

TextMeasurement VisualField::measure(const WorkbenchTheme& theme, DpiScale scale) const {
  if (!table()) return row.measure(rich, theme, scale);
  return measure_rich_text(text(), row.cells[column].runs, theme.font, row.size, scale);
}

std::size_t VisualField::display(std::size_t position) const {
  const auto at = row.display(position, rich);
  return table() ? row.in_cell(column, at) : at;
}

std::size_t VisualField::pointer_source(const TextMeasurement& line, TextVisualCaret hit) const {
  auto byte = hit.byte_offset;
  if (table()) {
    const auto& cell = row.preview.cells[column];
    if (byte >= text().size()) return row.offset + cell.right;
    byte += cell.begin;
  }
  const auto fallback = row.source(byte, rich);
  if (!rich || !reordered()) return fallback;
  const auto candidate = source(hit);
  if (!candidate || *candidate == fallback) return fallback;
  // Only a split caret disambiguates source sides. A click on a common
  // edge of adjacent links still belongs to the following label.
  const auto end = line.grapheme_columns.size();
  const auto x = text_visual_caret_x(line, 0, end, hit.byte_offset, TextCaretAffinity::upstream);
  return x == text_visual_caret_x(line, 0, end, hit.byte_offset) ? fallback : *candidate;
}

std::optional<std::size_t> VisualField::source(TextVisualCaret stop) const {
  const auto at = stop.byte_offset;
  const auto label = text();
  if (at > label.size()) return {};
  // Markdown attaches skin tones even when the renderer gives them a
  // separate column. A style boundary is not permission to split one.
  if (at && at < label.size() && !cursor_restart(label, at)) {
    std::size_t boundary = 0;
    while (boundary < at) boundary = next_cursor(label, boundary);
    if (boundary != at) return {};
  }
  if (!rich || row.literal) return row.offset + at;
  const auto& map = row.preview.bytes;
  const auto pos = (table() ? row.preview.cells[column].begin : 0) + at;
  std::size_t raw = map[pos];
  if (at && stop.affinity == TextCaretAffinity::upstream) {
    // Repeated offsets belong to one generated marker, not to editable
    // letters. Advancing its opener by one could split ![ or a checkbox.
    if ((at > 1 && map[pos - 1] == map[pos - 2]) || map[pos - 1] == map[pos]) return {};
    // The tail belongs before closing Markdown delimiters, not after
    // invisible syntax introducing a subsequent span.
    raw = map[pos - 1] + 1;
  } else if (at < label.size() && map[pos] == map[pos + 1]) {
    return {};
  } else if (table() && at == label.size()) {
    raw = row.preview.cells[column].right;
  } else if (raw && row.raw[raw - 1] == '\\' && (!at || map[pos - 1] != raw - 1)) {
    --raw;
  }
  // Multiple synthetic bytes (e.g. [img]) can share a source offset.
  // Never move to a stop that cannot be projected back onto this field.
  const auto byte = row.offset + raw;
  if (raw > row.raw.size() || display(byte) != at || (table() && row.column(byte) != column)) return {};
  return byte;
}

} // namespace cgpui::markdown::detail

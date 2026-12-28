#include "workspace_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

void Workspace::State::exit_table_range() {
  // A linear selection never includes the intervening rows or the rule.
  if (editor.table_range()) (void)editor.select(editor.anchor(), editor.head());
}

bool Workspace::State::range_key(const KeyboardKey& event) {
  const auto code = event.key_code;
  const bool command = event.modifiers.control || event.modifiers.super;
  if (command && event.modifiers.shift && code >= 37 && code <= 40 && editor.table_cell()) {
    (void)editor.extend_table_range((code == 40) - (code == 38), (code == 39) - (code == 37));
    return true;
  }
  if (!editor.table_range()) return false;
  if (code == 27) {
    exit_table_range();
    return true;
  }
  if (!command && (code == 8 || code == 46)) {
    if (!event.repeated) (void)editor.clear_table_range();
    return true;
  }
  return false;
}

bool Workspace::State::paste(std::string_view text) {
  if (rich) {
    // An explicit rectangle always accepts only structural paste. A
    // tab-separated clipboard can also start a rectangle at one cell.
    bool cells = editor.table_range().has_value();
    if (!cells && text.contains('\t')) {
      const auto cell = editor.table_cell();
      const auto [a, b] = std::minmax({editor.anchor(), editor.head()});
      cells = cell && (a == b || (a >= cell->begin && b <= cell->end));
    }
    if (cells) {
      (void)editor.paste_table_range(text);
      return true; // Never fall back to a raw splice after a rejected paste.
    }
  }
  return rich ? editor.replace_visible(text) : editor.replace(text);
}

void Workspace::State::paint_source_range(PaintList& list, std::size_t index,
                                          const TableRange& range, Color ink, bool rich,
                                          const TextMeasurement* measured) const {
  const auto& row = rows[index];
  const auto [left, right] = std::minmax(range.anchor_column, range.head_column);
  if (!range.contains(top + index, left)) return;
  // One strip per selected physical row, including the inner separators
  // and padding but excluding outer pipes. Never shape once per column.
  detail::TableRow fields(editor.document().line(top + index));
  std::size_t begin = 0;
  for (std::size_t i = 0; i <= right; ++i) {
    const auto field = fields.next();
    if (!field) return;
    if (i == left) begin = field->begin;
    if (i == right)
      paint_selection(list, line_rect(index, rich), row.raw, 14,
                      std::clamp(begin, row.slice, row.slice + row.raw.size()) - row.slice,
                      std::clamp(field->end, row.slice, row.slice + row.raw.size()) - row.slice, ink, {}, measured);
  }
}

} // namespace cgpui::markdown

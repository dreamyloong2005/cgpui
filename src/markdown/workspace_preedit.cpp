#include "workspace_internal.hpp"
#include "cgpui/ui/text_model.hpp"

#include <algorithm>

namespace cgpui::markdown {

void Workspace::State::make_draft(const Row& row, std::string_view text,
                                  std::size_t anchor, std::size_t head) {
  TextModel local{std::string(text)};
  local.set_selection(anchor, head);
  local.set_composition(text_composition_from_ime(*preedit));

  std::string_view prefix, suffix;
  // A short (even empty) source row can acquire context when the
  // selection removes its hard break. Never join a projected field or
  // table cell to raw bytes using its display offsets.
  const auto row_end = row.offset + row.raw.size();
  const bool outside = editor.anchor() < row.offset || editor.anchor() > row_end;
  if (row.literal || (outside && (!rich || (row.cells.empty() && text == row.raw)))) {
    const auto& doc = editor.document();
    // The local model owns the visible part of the replacement. Outside
    // it, keep only the two unselected tails, even across hard breaks.
    // Locate the endpoint lines directly: never scan the deleted rows.
    const auto begin = std::min(editor.anchor(), row.offset);
    const auto end = std::max(editor.anchor(), row_end);
    const auto first = doc.line_at(begin);
    const auto last = doc.line_at(end);
    const auto left = doc.line(first);
    const auto right = first == last ? left : doc.line(last);
    constexpr auto limit = TextBidiWindow::max_paragraph_bytes;
    if (left.size() <= limit && right.size() <= limit) {
      prefix = left.substr(0, begin - doc.line_start(first));
      suffix = right.substr(end - doc.line_start(last));
    }
  }
  draft.emplace(local, theme.font, rich ? row.size : 14.0F, scale, 0.0F, prefix, suffix);
}

} // namespace cgpui::markdown

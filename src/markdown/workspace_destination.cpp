#include "workspace_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

std::optional<detail::LineWindow> Workspace::State::destination(bool label) const {
  if (!ready || !rich || preedit || search->open || selecting || editor.table_range()) return {};
  const auto& doc = editor.document();
  const auto head = editor.head();
  const auto line = doc.line_at(head);
  if (line < top || line - top >= rows.size()) return {};
  const auto& row = rows[line - top];
  const auto& targets = row.preview.destinations;
  if (targets.empty() || row.literal || row.offset != doc.line_start(line)) return {};
  // Input may arrive before the next layout. An edit can turn the same
  // bytes into code, so require the original block and not just the text.
  const auto block = doc.block_at(row.offset);
  if (!block || block->id != row.id || row.offset - block->begin != row.local) return {};
  const auto [first, last] = std::minmax({editor.anchor(), head});
  // A click after the final visible character can map past the hidden ')'.
  // At a shared boundary the next generated [img] marker takes precedence.
  for (auto i = targets.rbegin(); i != targets.rend(); ++i) {
    if (first < row.offset + i->opener || last > row.offset + i->end + 1) continue;
    const auto begin = label ? i->label : i->begin;
    const auto end = label ? i->begin - 2 : i->end;
    // Don't offer a selection that would split a source grapheme.
    // Only bounded non-literal rows get here, never a full long line.
    std::size_t at = 0;
    for (const auto edge : {begin, end}) {
      if (detail::cursor_restart(row.raw, edge)) at = edge;
      else while (at < edge) at = detail::next_cursor(row.raw, at);
      if (at != edge) return {};
    }
    return detail::LineWindow{row.offset + begin, row.offset + end};
  }
  return {};
}

bool Workspace::preview_has_destination() const {
  return state_->destination().has_value();
}

bool Workspace::preview_has_label() const {
  return state_->destination(true).has_value();
}

} // namespace cgpui::markdown

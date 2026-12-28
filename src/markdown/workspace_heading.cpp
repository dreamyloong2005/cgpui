#include "workspace_internal.hpp"

namespace cgpui::markdown {

bool Workspace::State::heading_edge(bool enter) {
  if (editor.anchor() != editor.head() || editor.table_range()) return false;
  const auto& doc = editor.document();
  const auto line = doc.line_at(editor.head());
  const auto start = doc.line_start(line);
  const auto block = doc.block_at(start);
  if (!block || block->kind != BlockKind::heading) return false;
  const auto raw = doc.line(line);
  if (raw.size() > detail::line_budget) return false;

  // Use exactly the hit-tested projection. Another input can arrive
  // before layout or after scrolling the active line off the page.
  const auto* cached = line >= top && line - top < rows.size() ? &rows[line - top] : nullptr;
  detail::Preview projected;
  const auto* view = &projected;
  if (cached && cached->id == block->id && cached->offset == start) {
    if (cached->literal) return false;
    view = &cached->preview;
  } else {
    projected = detail::preview(raw, block->kind, true, true, theme);
    if (projected.text.size() > detail::line_budget) return false;
  }
  const auto at = editor.head() - start;
  if (enter) {
    if (at < view->bytes.back() && !view->text.empty()) return false;
    (void)editor.finish_heading();
  } else {
    if (at > view->bytes.front() && !view->text.empty()) return false;
    (void)editor.set_heading(0);
  }
  // A refused demotion must not fall through to deleting one byte
  // of an opening delimiter or exposing an unsafe block.
  return true;
}

} // namespace cgpui::markdown

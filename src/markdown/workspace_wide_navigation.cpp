#include "workspace_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

// Both panes display the same literal source. Keep one index, including
// negative results, independent of font, pan and the last projected slice.
void Workspace::State::index_wide(std::size_t line) {
  const auto& doc = editor.document();
  const auto base = doc.line_start(line);
  if (wide_revision == editor.revision() && wide_base == base) return;
  wide_order = TextBidiNavigation::resolve(doc.line(line));
  wide_revision = editor.revision();
  wide_base = base;
}

std::optional<bool> Workspace::State::move_wide(std::size_t line, bool right, bool extend) {
  index_wide(line);
  const auto head = editor.head() - wide_base;
  const auto anchor = editor.anchor();
  if (!extend && editor.head() != anchor) {
    if (!wide_order || editor.document().line_at(anchor) != line) return {};
    const auto [a, b] = std::minmax({head, anchor - wide_base});
    auto stop = wide_order->selection_edge(a, b, right);
    while (stop && a <= stop->byte_offset && stop->byte_offset <= b) {
      if (select_visual(wide_base + stop->byte_offset, stop->affinity, false)) return true;
      stop = wide_order->step(*stop, !right);
    }
    return {};
  }
  if (wide_order) {
    if (!wide_order->contains(head)) return {};
    TextVisualCaret from{head, visual.affinity(editor, rich)};
    while (auto stop = wide_order->step(from, right)) {
      // Editor::select enforces Markdown's extra grapheme constraints,
      // including a skin tone that occupies a separate renderer column.
      if (select_visual(wide_base + stop->byte_offset, stop->affinity, extend)) return true;
      from = *stop;
    }
  } else if (head != (right ? editor.document().line(line).size() : 0)) {
    return {};
  }
  return cross_visual(line, right, extend, wide_order.has_value());
}

std::optional<bool> Workspace::State::enter_wide(std::size_t line, bool right, bool extend, bool reordered) {
  index_wide(line);
  if (!wide_order) {
    if (!reordered) return {};
    const auto end = wide_base + editor.document().line(line).size();
    return select_visual(right ? wide_base : end,
                         right ? TextCaretAffinity::downstream : TextCaretAffinity::upstream, extend);
  }
  auto stop = wide_order->line_edge(!right);
  while (stop) {
    if (select_visual(wide_base + stop->byte_offset, stop->affinity, extend)) return true;
    stop = wide_order->step(*stop, right);
  }
  return false;
}

} // namespace cgpui::markdown

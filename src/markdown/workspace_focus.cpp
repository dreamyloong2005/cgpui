#include "workspace_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown {

void Workspace::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                                bool focus) {
  auto& s = *state_;
  if (!s.ready) return;
  for (const bool rich : {false, true}) {
    const auto head = s.editor.document().line_at(s.editor.head());
    auto value = "Line " + std::to_string(head + 1) + " of " +
        std::to_string(s.editor.document().line_count());
    if (head >= s.top && head < s.top + s.rows.size()) {
      const auto& row = s.rows[head - s.top];
      if (row.literal) value += " [source bytes " + std::to_string(row.slice) + ".." +
          std::to_string(row.slice + row.raw.size()) + "]";
      value += ": ";
      value += row.text(rich);
    }
    if (const auto range = s.editor.table_range()) {
      value += "  [Cells " + std::to_string(range->anchor_row + 1) + ":" +
          std::to_string(range->anchor_column + 1) + " to " + std::to_string(range->head_row + 1) +
          ":" + std::to_string(range->head_column + 1) + "]";
    }
    builder.add(parent, WidgetNode{.role = AccessibilityRole::text_input,
        .name = rich ? "Markdown preview" : "Markdown source", .value = std::move(value),
        .bounds = s.panes[rich], .focusable = true, .hit_testable = true, .cursor = CursorShape::text},
        true, &s.ids[rich]);
  }
  if (std::exchange(s.search->restore, false) || focus) builder.request_focus(&s.ids[s.rich]);
  if (s.search->open) s.search->append(builder, parent);
}

void Workspace::State::cancel_composition() {
  if (search->cancel() || preedit) discard_commit = true;
  preedit.reset();
  draft.reset();
}

bool Workspace::take_cancelled_preedit() {
  return std::exchange(state_->discard_commit, false);
}

bool Workspace::search_focused(const WindowRuntimeContext& cx) const {
  return state_->ready && state_->search->field(cx.input_state().keyboard_focus_element_owner).has_value();
}

ViewInputState Workspace::State::live_input(const WindowRuntimeContext& cx) {
  // The dispatch snapshot predates focus requests in builder.install()
  // and events pumped by a clipboard service.
  if (cx.window_runtime_id == cx.runtime.root_window_runtime_id())
    return cx.runtime.input_state();
  const auto* record = cx.runtime.window_runtime_record(cx.window_runtime_id);
  return record && record->active ? record->input : ViewInputState{};
}

void Workspace::sync_focus(const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto owner = State::live_input(cx).keyboard_focus_element_owner;
  s.focused = s.ready && owner && (owner == s.ids[0] || owner == s.ids[1]);
  if (s.search->sync(owner, cx, s.discard_commit)) {
    s.installed_ime = true;
    if (s.preedit) {
      s.discard_commit = true;
      s.preedit.reset();
      s.draft.reset();
    }
    return;
  }
  if (!s.focused || (owner == s.ids[1]) != s.rich) {
    s.cancel_composition();
    if (s.focused) {
      s.rich = owner == s.ids[1];
      if (!s.rich) s.exit_table_range();
      s.place();
    }
  }
  if (!s.focused || !s.caret) {
    if (s.installed_ime) cx.platform_window.set_ime_text_input_placement(std::nullopt);
    s.installed_ime = false;
    return;
  }

  const auto& doc = s.editor.document();
  const auto line = doc.line_at(s.editor.head());
  const auto& row = s.rows[line - s.top];
  const auto offset = row.offset;
  const std::string_view text = row.raw;
  const auto at = s.editor.head() - offset;
  const auto anchor = std::clamp(s.editor.anchor(), offset, offset + text.size()) - offset;
  // Give the platform one visible source window, not a copy of the whole document.
  const auto& old = cx.platform_window.state().ime_text_input_placement;
  const auto candidate = *s.caret;
  const auto rect = s.preedit && s.draft ? s.draft->start_rect(s.draft_bounds.origin) : candidate;
  const auto same = [](Rect a, Rect b) {
    return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
           a.size.width == b.size.width && a.size.height == b.size.height;
  };
  if (!s.installed_ime || !old || old->byte_offset != at || old->selection_anchor != anchor ||
      old->surrounding_text != text || !same(old->rect, rect) ||
      !old->candidate_rect || !same(*old->candidate_rect, candidate)) {
    cx.platform_window.set_ime_text_input_placement(ImeTextInputPlacement{
        .rect = rect, .candidate_rect = candidate, .byte_offset = at,
        .surrounding_text = std::string(text), .selection_anchor = anchor});
  }
  s.installed_ime = true;
}

} // namespace cgpui::markdown

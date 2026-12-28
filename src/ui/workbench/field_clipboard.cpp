#include "cgpui/ui/detail/field_clipboard.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/text_model.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace cgpui::detail {
namespace {

bool same_focus(const WindowRuntimeContext& cx) {
  const auto matches = [&](const ViewInputState& input) {
    return cx.input.focused == input.focused &&
           cx.input.keyboard_focus_owner == input.keyboard_focus_owner &&
           cx.input.keyboard_focus_element_owner == input.keyboard_focus_element_owner;
  };
  if (cx.window_runtime_id == cx.runtime.root_window_runtime_id())
    return matches(cx.runtime.input_state());
  const auto* record = cx.runtime.window_runtime_record(cx.window_runtime_id);
  return record && record->active && matches(record->input);
}

} // namespace

std::optional<std::string> field_clipboard_edit(
    const TextModel& model, const WindowRuntimeContext& cx, std::uint32_t code, bool& busy) {
  if (busy || model.has_composition() || (code != 'V' && model.selection().collapsed)) return {};
  struct Reset {
    bool& flag;
    ~Reset() { flag = false; }
  } reset{busy};
  busy = true;
  if (code == 'C') {
    (void)cx.runtime.write_clipboard_text(model.selected_text());
    return {};
  }

  const auto anchor = model.selection_anchor(), head = model.selection_head();
  const auto revision = model.edit_history_status().revision;
  // A host can reseed the field with a new TextModel whose history starts
  // at the same revision. Don't keep any borrowed view over the service.
  const std::string original(model.text());
  std::optional<std::string> edit;
  if (code == 'X') {
    if (!cx.runtime.write_clipboard_text(model.selected_text())) return {};
    edit.emplace();
  } else if (code == 'V') {
    edit = cx.runtime.read_clipboard_text();
    if (!edit || edit->empty()) return {};
  }
  if (!same_focus(cx) || model.has_composition() ||
      model.selection_anchor() != anchor || model.selection_head() != head ||
      model.edit_history_status().revision != revision || model.text() != original) return {};
  return edit;
}

} // namespace cgpui::detail

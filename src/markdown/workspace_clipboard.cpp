#include "workspace_internal.hpp"
#include "editor_visible_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>

namespace cgpui::markdown {

bool Workspace::State::clipboard_key(const KeyboardKey& event, const WindowRuntimeContext& cx) {
  // Some native services pump events. Never dispatch a second transfer
  // through this workspace while the first one is in the service.
  if (clipboard_busy) return true;
  struct Transfer {
    bool& busy;
    ~Transfer() { busy = false; }
  } transfer{clipboard_busy};
  clipboard_busy = true;

  const auto revision = editor.revision();
  const auto anchor = editor.anchor(), head = editor.head();
  const auto range = editor.table_range();
  const auto pane = rich;
  const auto owner = ids[pane];
  const auto current = [&] {
    const auto input = live_input(cx);
    return ready && !selecting && !preedit && !search->composing() && !search->requesting_focus() &&
           rich == pane && ids[pane] == owner && input.keyboard_focus_element_owner == owner &&
           input.focused == cx.input.focused && editor.revision() == revision &&
           editor.anchor() == anchor && editor.head() == head && editor.table_range() == range;
  };

  const auto code = event.key_code;
  if (code == 'V') {
    const auto text = cx.runtime.read_clipboard_text();
    if (text && !text->empty() && current()) return paste(*text);
    return true;
  }

  // Own the selected bytes across the callback, never the entire document.
  const bool cells = pane && range && !event.modifiers.shift;
  std::optional<std::string> text;
  if (cells) {
    if (event.repeated) return true;
    text = editor.copy_table_range();
  } else if (pane) {
    text = detail::copy_visible_selection(editor);
  } else if (anchor != head) {
    const auto [a, b] = std::minmax(anchor, head);
    text.emplace(editor.document().source().substr(a, b - a));
  }
  if (text && cx.runtime.write_clipboard_text(*text) && code == 'X' && current()) {
    if (cells) (void)editor.clear_table_range();
    else if (pane) (void)editor.erase_visible(-1);
    else return editor.replace("");
  }
  return true;
}

} // namespace cgpui::markdown

#pragma once

#include "cgpui/app/window.hpp"
#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace cgpui_test {

// Use at the end of a TestApp scenario. A nested host event can retire the
// search bar while the installed tree still focuses its old text input.
inline bool close_during_paste(cgpui::TestAppWindow& window) {
  using namespace cgpui;
  struct Service final : Clipboard {
    View* root;
    const WindowRuntimeContext* context;
    mutable bool closed = false;
    bool write_text(std::string_view) override { return false; }
    std::optional<std::string> read_text() const override {
      closed = root->handle_event(KeyboardKey{.key_code = 27}, *context).consumed;
      return "stale paste";
    }
  };
  bool handled = false;
  window.window().with_context([&](const WindowRuntimeContext& cx) {
    Service service;
    service.context = &cx;
    service.root = window.root_view();
    cx.runtime.set_clipboard(&service);
    KeyboardKey paste{.key_code = 'V', .modifiers = {.control = true}};
    handled = service.root->handle_event(paste, cx).consumed && service.closed;
    cx.runtime.set_clipboard(nullptr);
  });
  window.draw_frame();
  return handled;
}

} // namespace cgpui_test

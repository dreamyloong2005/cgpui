#include "cgpui/data_grid/editor.hpp"
#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct ReentrantClipboard final : Clipboard {
  std::string text;
  std::function<void()> callback;

  std::optional<std::string> read_text() const override {
    if (callback) callback();
    return text;
  }
  bool write_text(std::string_view selection) override {
    text = selection;
    if (callback) callback();
    return true;
  }
};

struct EditorView final : View {
  GridEditor editor{{733, 5}, "draft"};
  AnyElement render(ViewContext& cx) override {
    editor.layout({{12, 30}, {150, 32}}, cx);
    return {};
  }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return editor.handle_event(event, cx);
  }
};
} // namespace

int main() {
  using namespace cgpui;
  ReentrantClipboard clipboard;
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(340, 220), std::make_unique<EditorView>());
  win.window().with_context([&](const WindowRuntimeContext& cx) { cx.runtime.set_clipboard(&clipboard); });
  win.draw_frame();
  auto& editor = win.root_view_as<EditorView>()->editor;
  const auto key = [&](unsigned code, bool control = false, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = control}});
  };

  // The write copied all five characters. Its callback selected only the last.
  clipboard.callback = [&] { key(35); key(37, false, true); };
  key('X', true);
  CHECK(clipboard.text == "draft" && editor.text() == "draft");
  clipboard.callback = {};
  key('C', true);
  CHECK(clipboard.text == "t");
  clipboard.callback = [&] { key('A', true); };
  key('V', true);
  CHECK(editor.text() == "draft");

  // A same-length edit restores the original selection offsets.
  clipboard.callback = [&] {
    (void)win.dispatch_platform_event(TextInput{.text = "fresh"});
    key('A', true);
  };
  key('X', true);
  CHECK(clipboard.text == "draft" && editor.text() == "fresh");
  clipboard.callback = {};
  key('Z', true);
  CHECK(editor.text() == "draft");
  key('A', true);
  clipboard.text = "旧";
  clipboard.callback = [&] { (void)win.dispatch_platform_event(ImeComposition{.text = "xin"}); };
  key('V', true);
  CHECK(editor.composing() && editor.text() == "draft");
  clipboard.callback = {};
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  key('Y', true);
  CHECK(editor.text() == "fresh");

  key('A', true);
  key('X', true);
  CHECK(editor.text().empty() && clipboard.text == "fresh");
  key('V', true);
  CHECK(editor.text() == "fresh");
  key('Z', true);
  CHECK(editor.text().empty());
  key('Z', true);
  CHECK(editor.text() == "fresh");

  // Keep the retired editor alive to observe late writes to the old cell.
  key('A', true);
  clipboard.text = "replacement";
  clipboard.callback = [&] {
    win.window().with_context([&](const WindowRuntimeContext& cx) { editor.dismiss(cx); });
  };
  key('V', true);
  clipboard.callback = {};
  CHECK(editor.text() == "fresh");
  CHECK(win.dispatch_platform_event(TextInput{.text = "late"}));
  CHECK(editor.text() == "fresh");
  return 0;
}

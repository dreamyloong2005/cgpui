#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/search_field.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <functional>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct Host final : View {
  SearchField field;
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) override {
    return field.input(event, cx) ? EventResult::consumed_event() : EventResult::unhandled();
  }
};

struct Service final : Clipboard {
  std::string text;
  std::function<void()> callback;
  bool write_text(std::string_view value) override {
    text = value;
    if (callback) callback();
    return true;
  }
  std::optional<std::string> read_text() const override {
    if (callback) callback();
    return text;
  }
};
} // namespace

int main() {
  Service service;
  TestApp app;
  auto window = app.open_window(WindowOptions{}, std::make_unique<Host>());
  auto& field = window.root_view_as<Host>()->field;
  window.window().with_context([&](const WindowRuntimeContext& cx) { cx.runtime.set_clipboard(&service); });
  window.draw_frame();
  const auto key = [&](unsigned code, bool command = true) {
    window.dispatch_keystroke({.key_code = code, .modifiers = {.control = command}});
  };
  field.seed("abc");
  service.callback = [&] { key(36, false); }; // Collapse to start while writing.
  key('X');
  CHECK(service.text == "abc" && field.text() == "abc");
  field.select_all();
  service.callback = [&] { field.seed("xyz"); }; // Same length, selection and history revision.
  key('V');
  CHECK(field.text() == "xyz");
  // A new session can also have identical bytes. Nested commands must
  // neither write again nor clear the outer cancellation.
  service.callback = [&] { field.seed("xyz"); key('C'); };
  key('V');
  CHECK(field.text() == "xyz" && service.text == "abc");
  key('X');
  CHECK(field.text() == "xyz" && service.text == "xyz");
  service.callback = [&] { field.cancel(); };
  key('X');
  CHECK(field.text() == "xyz");
  service.callback = [&] { (void)window.dispatch_platform_event(ImeComposition{.text = "hua"}); };
  service.text = "abc";
  key('V');
  CHECK(field.composing() && field.text() == "xyz");
  field.cancel();
  unsigned calls = 0;
  service.callback = [&] { if (++calls == 1) key('V'); };
  key('C');
  CHECK(calls == 1 && service.text == "xyz" && field.text() == "xyz");
  service.callback = {};
  key('X');
  CHECK(field.text().empty() && service.text == "xyz");
  key('V');
  CHECK(field.text() == "xyz");
  key('Z');
  CHECK(field.text().empty());
  key('Z');
  CHECK(field.text() == "xyz");
  return 0;
}

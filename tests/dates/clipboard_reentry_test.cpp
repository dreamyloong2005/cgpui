#include "../../examples/dates/scene.hpp"
#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
struct ReentrantClipboard final : cgpui::Clipboard {
  std::string text;
  std::function<void()> callback;

  std::optional<std::string> read_text() const override {
    if (callback) callback();
    return text;
  }

  bool write_text(std::string_view value) override {
    text = value;
    if (callback) callback();
    return true;
  }
};
} // namespace

int main() {
  using namespace cgpui;
  ReentrantClipboard clipboard;
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(940, 640), lab::dates::make_dates());
  auto& range = w.root_view_as<lab::dates::Scene>()->range;
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.runtime.set_clipboard(&clipboard); });
  w.draw_frame();
  const auto key = [&](unsigned code, bool ctrl = false, bool shift = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = ctrl}});
    w.draw_frame();
  };
  const auto calendar = w.input_state().keyboard_focus_element_owner;
  key(9, false, true);
  const auto end = w.input_state().keyboard_focus_element_owner;
  CHECK(end && end != calendar && w.dispatch_platform_event(TextInput{.text = "2024-03-01"}));
  key(9, false, true);
  const auto start = w.input_state().keyboard_focus_element_owner;
  CHECK(start && start != end && w.dispatch_platform_event(TextInput{.text = "2024-02-27"}));
  key('A', true);

  // The service copied the old selection, not the character selected while writing.
  clipboard.callback = [&] { key(36); key(39, false, true); };
  key('X', true);
  CHECK(clipboard.text == "2024-02-27" && range.draft() == "2024-02-27");
  clipboard.callback = {};
  key('X', true);
  CHECK(clipboard.text == "2" && range.draft() == "024-02-27");
  key('V', true);
  CHECK(range.draft() == "2024-02-27");

  // A new draft may have the same length and selection as the old draft.
  key('A', true);
  clipboard.text = "1999-01-01";
  clipboard.callback = [&] {
    (void)w.dispatch_platform_event(TextInput{.text = "2024-02-28"});
    key('A', true);
  };
  key('V', true);
  CHECK(range.draft() == "2024-02-28");

  clipboard.callback = [&] { (void)w.dispatch_platform_event(ImeComposition{.text = "nian"}); };
  key('V', true);
  key(13); // Enter must stay with the new composition.
  CHECK(range.draft() == "2024-02-28" && !range.value());
  CHECK(w.input_state().keyboard_focus_element_owner == start);
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "2024-02-29"}));
  CHECK(range.draft() == "2024-02-29");

  // Tab lays out a fresh editor for the second field before the read returns.
  // Neither the stale paste nor the outer event's draft mirror may cross fields.
  key('A', true);
  clipboard.callback = [&] { key(9); };
  key('V', true);
  CHECK(w.input_state().keyboard_focus_element_owner == end);
  CHECK(range.draft() == "2024-02-29" && range.draft(1) == "2024-03-01");
  clipboard.callback = {};
  key('C', true);
  CHECK(clipboard.text == "2024-03-01");
  key(13);
  CHECK(range.value() == DateRange{{2024, 2, 29}, {2024, 3, 1}});
  return 0;
}

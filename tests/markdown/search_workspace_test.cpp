#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true}, shift{.shift = true};
  constexpr KeyboardModifiers all{.shift = true, .control = true};
  constexpr std::string_view find = "Markdown find", replacement = "Markdown replacement";
  const std::string needle = "海湾", change = "船";
  std::string rows;
  for (int i = 0; i < 45; ++i) rows += "# Station " + std::to_string(i) + "\n";
  const auto notebook = [&](const std::string& first, const std::string& rest) {
    return "# **" + first + "**\r\n" + rows + "## " + rest + " 和 " + rest + ".";
  };
  const auto original = notebook(needle, needle), once = notebook(change, needle);
  const auto changed = notebook(change, change);
  const auto first = original.find(needle), second = original.find(needle, first + 1);
  const auto third = original.rfind(needle);

  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(e.reset(original) && e.find(needle));
  auto win = app.open_window(WindowOptions{}.size(1120, 720), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto focused = [&](std::string_view name) {
    const auto item = node(name);
    return item.role == AccessibilityRole::text_input && item.focusable && item.element_id &&
           item.element_id == win.input_state().keyboard_focus_element_owner;
  };
  const auto click = [&](std::string_view name) {
    const auto item = node(name);
    if (item.role != AccessibilityRole::button || !item.bounds || !item.enabled) return false;
    const auto [p, size] = *item.bounds;
    if (size.width <= 0 || size.height <= 0) return false;
    const Point center{p.x + size.width / 2, p.y + size.height / 2};
    win.dispatch_pointer_button(MouseButton::left, true, center);
    win.dispatch_pointer_button(MouseButton::left, false, center);
    win.draw_frame();
    return true;
  };
  const auto match = [&](std::size_t pos) {
    return e.anchor() == pos && e.head() == pos + needle.size() && d.source().substr(pos, needle.size()) == needle;
  };
  win.draw_frame();
  CHECK(!w.search_open() && focused("Markdown source") && match(first));
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}) && w.composing());
  key('F', ctrl);
  key('H', cmd);
  CHECK(w.composing() && !w.search_open() && match(first));
  key(27);
  CHECK(win.dispatch_platform_event(TextInput{.text = "late", .composed = true}));
  CHECK(!w.composing() && d.source() == original && !e.can_undo());

  // Typing replaces the whole prefilled query, not the document selection.
  key('F', ctrl);
  CHECK(w.search_open() && focused(find) && node(find).value == needle);
  CHECK(win.dispatch_platform_event(TextInput{"潮"}) && node(find).value == "潮");
  key('Z', ctrl);
  CHECK(node(find).value == needle && d.source() == original && !e.can_undo() && match(first));
  key(13);
  CHECK(match(second) && w.first_line() && focused(find));
  key(13, shift);
  CHECK(match(first) && !w.first_line());
  key(114, shift); // Shift+F3 wraps to the last match.
  CHECK(match(third) && w.first_line());
  key(114);
  CHECK(match(first) && !w.first_line());

  key('H', cmd);
  CHECK(focused(replacement) && win.dispatch_platform_event(TextInput{change}));
  CHECK(node(replacement).value == change);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}) && w.composing());
  key('F', ctrl);
  key(114);
  key(13);
  key(13, all);
  CHECK(w.composing() && focused(replacement) && match(first) && d.source() == original);
  key(27);
  CHECK(w.search_open() && !w.composing() && focused(replacement));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(node(replacement).value == change && d.source() == original);
  key(13);
  CHECK(d.source() == once && match(once.find(needle)) && w.first_line() && focused(replacement));

  // Two live histories: undo in the field must not undo the replacement.
  key('A', ctrl);
  CHECK(win.dispatch_platform_event(TextInput{"wrong"}) && node(replacement).value == "wrong");
  key('Z', ctrl);
  CHECK(node(replacement).value == change && d.source() == once && e.can_undo());
  key(13, all);
  CHECK(d.source() == changed && w.search_open());
  key(27);
  CHECK(!w.search_open() && focused("Markdown source") && !node(find).bounds && !node(replacement).bounds);
  key('Z', ctrl);
  CHECK(d.source() == once && match(once.find(needle)));
  key('Z', ctrl);
  CHECK(d.source() == original && !e.can_undo() && match(first));

  // Click the actual accessible button bounds; no hard-coded toolbar coordinates.
  key(117); // F6
  CHECK(w.preview_active() && focused("Markdown preview"));
  key('F', cmd);
  CHECK(focused(find) && node(find).value == needle);
  CHECK(click("Next match") && match(second));
  CHECK(click("Previous match") && match(first));
  key('H', ctrl);
  CHECK(focused(replacement));
  key('A', ctrl);
  CHECK(win.dispatch_platform_event(TextInput{change}));
  CHECK(click("Replace") && d.source() == once && match(once.find(needle)));
  CHECK(click("Replace all") && d.source() == changed);
  CHECK(click("Close search") && !w.search_open() && w.preview_active() && focused("Markdown preview"));
  key('Z', ctrl);
  key('Z', ctrl);
  CHECK(d.source() == original && !e.can_undo() && match(first));
  key('H', ctrl);
  key('A', ctrl);
  CHECK(win.dispatch_platform_event(TextInput{change}));
  key('F', ctrl);
  CHECK(focused(find));
  key(13, all);
  CHECK(d.source() == changed);
  key(27);
  CHECK(!w.search_open() && focused("Markdown preview"));
  key('Z', ctrl);
  CHECK(d.source() == original && !e.can_undo());

  // A multiline selection is not a single-line query. A live IME commit
  // edits only the field, even with the entire document selected.
  key('A', ctrl);
  key('F', ctrl);
  CHECK(focused(find) && node(find).value.find_first_of("\r\n") == std::string::npos);
  key('A', ctrl);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}) && w.composing());
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = needle}));
  CHECK(!w.composing() && node(find).value == needle && d.source() == original && !e.can_undo());
  key(27);
  CHECK(focused("Markdown preview") && !w.search_open());
  return 0;
}

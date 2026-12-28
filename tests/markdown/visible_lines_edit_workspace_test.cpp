#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ << "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  constexpr Text before = "- [x] **aX**\nmiddle\n- [ ] [xy](west)";
  constexpr auto a = before.find('X'), b = before.find('y');
  const std::string selected(before.substr(a, b - a));
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto pane = [&](Text source, Text preview, bool rich) {
    const auto frame = observer.latest(win);
    if (!frame || w.preview_active() != rich || doc.source() != source) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto node = rich ? p : s;
    return node->element_id && frame->input.keyboard_focus_element_owner == node->element_id &&
           s->value == "Line 1 of 1: " + std::string(source) && p->value == "Line 1 of 1: " + std::string(preview);
  };
  win.draw_frame();
  key(117); // Preview.
  enum Action { type, compose, paste, cut, backspace, erase };
  for (bool reverse : {false, true}) {
    CHECK(e.reset(before));
    win.draw_frame();
    if (reverse) {
      key(40);
      key(40);
    }
    key(39);
    key(reverse ? 38 : 40, shift);
    key(reverse ? 38 : 40, shift);
    key(36, shift);
    key(39, shift);
    const auto selection = [&] {
      return doc.source() == before && e.anchor() == (reverse ? b : a) && e.head() == (reverse ? a : b);
    };
    CHECK(selection() && !w.preview_has_destination());
    key('C', ctrl);
    CHECK(selection() && app.read_from_clipboard() == selected);
    for (const auto action : {type, compose, paste, cut, backspace, erase}) {
      const auto rev = e.revision();
      CHECK(app.write_to_clipboard("untouched"));
      if (action == type) {
        CHECK(win.dispatch_platform_event(TextInput{.text = "港"}));
      } else if (action == compose) {
        CHECK(win.dispatch_platform_event(ImeComposition{.text = "gang"}));
        key(8);
        key(46);
        CHECK(w.composing() && selection() && e.revision() == rev && !e.can_undo());
        CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "港"}));
      } else if (action == paste) {
        CHECK(app.write_to_clipboard("港"));
        key('V', ctrl);
      } else if (action == cut) {
        key('X', ctrl);
      } else key(action == backspace ? 8 : 46);
      win.draw_frame();
      const bool remove = action == cut || action == backspace || action == erase;
      const Text expected = remove ? "- [x] **a**[y](west)" : "- [x] **a**港[y](west)";
      const Text preview = remove ? "☑ ay" : "☑ a港y";
      const auto caret = expected.find("[y");
      CHECK(!w.composing() && pane(expected, preview, true) && w.preview_has_destination());
      CHECK(e.revision() == rev + 1 && e.can_undo() && !e.can_redo());
      CHECK(doc.line_count() == 1 && e.anchor() == caret && e.head() == caret);
      bool placed = false;
      win.window().with_context([&](const WindowRuntimeContext& cx) {
        const auto& ime = cx.platform_window.state().ime_text_input_placement;
        placed = ime && ime->surrounding_text == expected && ime->byte_offset == caret && ime->selection_anchor == caret;
      });
      CHECK(placed);
      key('P', both);
      CHECK(pane(expected, preview, false) && e.anchor() == expected.find("west") && e.head() == expected.find(')'));
      key('Z', ctrl);
      CHECK(selection() && !e.can_undo() && e.can_redo());
      CHECK(app.read_from_clipboard() == (action == cut ? selected : action == paste ? "港" : "untouched"));
      key(117);
      key('Y', ctrl);
      CHECK(pane(expected, preview, true) && e.head() == caret && e.anchor() == caret && !e.can_redo());
      key('Z', ctrl);
      CHECK(selection() && !e.can_undo() && e.revision() == rev + 4);
    }
  }
  for (Text middle : {"~~~\ncode\n~~~", "a|b\n---|---\nx|y"}) {
    const std::string source = "**ab**\n" + std::string(middle) + "\n[cd](path)";
    const auto right = source.rfind("d]");
    CHECK(e.reset(source) && e.select(right, 3));
    win.draw_frame();
    key(117);
    key(46);
    const auto raw = source.substr(0, 3) + source.substr(right);
    CHECK(doc.source() == raw);
    key('Z', ctrl);
    key(117);
    const auto rev = e.revision(), bytes = e.history_bytes();
    CHECK(bytes && e.can_redo() && app.write_to_clipboard("Q"));
    key(8);
    key(46);
    key('V', ctrl);
    CHECK(doc.source() == source && e.anchor() == right && e.head() == 3 && e.revision() == rev);
    CHECK(e.history_bytes() == bytes && !e.can_undo() && e.can_redo());
    key('Y', ctrl);
    CHECK(doc.source() == raw && !e.can_redo());
  }
  return 0;
}

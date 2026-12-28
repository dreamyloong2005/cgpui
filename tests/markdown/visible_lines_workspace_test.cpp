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

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  constexpr Text original = "# [**海👩🏽‍💻**](west) ###\r\nmiddle\n> 019) [X] [**e\u0301\\*岸**](east(a))\r# end";
  constexpr Text after = "# [**海**](west) ###\r\n> 019) [X] [**\\*岸**](east(a))\r# end";
  constexpr Text typed = "# [**海**](west) ###\r\n> 019) [X] [**港\\*岸**](east(a))\r# end";
  constexpr auto a = original.find("👩"), b = original.find("\\*"), caret = after.find("\\*");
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
  const auto panes = [&](Text source, Text preview, bool rich) {
    const auto frame = observer.latest(win);
    if (!frame || w.preview_active() != rich) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto focus = (rich ? p : s)->element_id;
    return focus && frame->input.keyboard_focus_element_owner == focus && s->value == source && p->value == preview;
  };
  win.draw_frame();
  key(117);
  for (bool reverse : {false, true}) {
    CHECK(e.reset(original));
    win.draw_frame();
    // Extend past a whole intervening row. Shift+Home then Shift+Right
    // puts the head after the first grapheme regardless of prefix width.
    if (reverse) {
      key(40);
      key(40);
    }
    key(39);
    key(reverse ? 38 : 40, shift);
    key(reverse ? 38 : 40, shift);
    key(36, shift);
    key(39, shift);
    const auto selected = [&] {
      return doc.source() == original && e.anchor() == (reverse ? b : a) && e.head() == (reverse ? a : b);
    };
    CHECK(selected() && !e.can_undo() && !w.preview_has_destination());
    const auto rev = e.revision();
    CHECK(win.dispatch_platform_event(ImeComposition{.text = "draft"}));
    key(13);
    CHECK(w.composing() && selected() && e.revision() == rev);
    key(27);
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
    CHECK(!w.composing() && selected() && !e.can_undo());
    key(13);
    CHECK(doc.source() == after && e.head() == caret && e.anchor() == caret && e.revision() == rev + 1);
    CHECK(panes("Line 2 of 3: > 019) [X] [**\\*岸**](east(a))", "Line 2 of 3: │ 019) ☑ *岸", true));
    bool placed = false;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      placed = ime && ime->surrounding_text == doc.line(1) && ime->byte_offset == doc.line(1).find("\\*") &&
               ime->selection_anchor == ime->byte_offset;
    });
    CHECK(placed && w.preview_has_destination());
    CHECK(win.dispatch_platform_event(ImeComposition{.text = "gang"}));
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "港"}));
    win.draw_frame();
    CHECK(doc.source() == typed && e.head() == typed.find("\\*") && e.anchor() == e.head());
    key('P', both);
    CHECK(e.anchor() == typed.find("east(a)") && e.head() == typed.find("east(a)") + Text("east(a)").size());
    CHECK(panes("Line 2 of 3: > 019) [X] [**港\\*岸**](east(a))", "Line 2 of 3: │ 019) ☑ 港*岸", false));
    key('Z', ctrl);
    CHECK(doc.source() == after && e.head() == caret);
    key('Z', ctrl);
    CHECK(selected() && !e.can_undo() && e.can_redo());
    if (reverse) CHECK(panes("Line 1 of 4: # [**海👩🏽‍💻**](west) ###", "Line 1 of 4: 海👩🏽‍💻", false));
    key('Y', ctrl);
    CHECK(doc.source() == after && e.head() == caret && e.can_redo());
    key('Z', ctrl);
    CHECK(selected());

    // Raw Enter and preview Shift+Enter still splice the selected bytes.
    const auto raw = std::string(original).replace(a, b - a, "\r\n");
    key(13);
    CHECK(doc.source() == raw && e.head() == a + 2);
    key('Z', ctrl);
    key(117);
    key(13, shift);
    CHECK(doc.source() == raw && e.head() == a + 2);
    key('Z', ctrl);
    CHECK(selected() && w.preview_active() && !e.can_undo());
  }

  // Neither a protected intervening block nor a hidden URL endpoint
  // permits a raw fallback. Keep the redo from the explicit raw break.
  for (Text middle : {"~~~\ncode\n~~~", "a|b\n---|---\nx|y", "middle"}) {
    const auto input = "**ab**\n" + std::string(middle) + "\n[cd](path)";
    const auto last = middle == "middle" ? input.find("ath") : input.find("d]");
    CHECK(e.reset(input) && e.select(last, 3));
    win.draw_frame();
    key(13, shift);
    const std::string raw(doc.source());
    key('Z', ctrl);
    const auto rev = e.revision(), bytes = e.history_bytes();
    CHECK(bytes && e.can_redo());
    key(13);
    CHECK(doc.source() == input && e.anchor() == last && e.head() == 3 && e.revision() == rev);
    CHECK(e.history_bytes() == bytes && !e.can_undo() && e.can_redo());
    key('Y', ctrl);
    CHECK(doc.source() == raw && !e.can_redo());
  }
  return 0;
}

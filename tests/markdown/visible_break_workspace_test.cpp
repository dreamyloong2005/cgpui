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
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto caret = [&](std::size_t at) { return e.anchor() == at && e.head() == at; };
  const auto panes = [&](Text raw, Text preview, bool rich = true) {
    const auto frame = observer.latest(win);
    if (!frame || w.preview_active() != rich) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto focus = (rich ? p : s)->element_id;
    return focus && focus == frame->input.keyboard_focus_element_owner && s->value == raw && p->value == preview;
  };
  const auto placement = [&](Text row, std::size_t offset) {
    bool matched = false;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      matched = ime && ime->surrounding_text == row && ime->selection_anchor == offset && ime->byte_offset == offset;
    });
    return matched;
  };

  CHECK(e.reset("**abcd**") && app.write_to_clipboard("untouched"));
  win.draw_frame();
  key(117);
  key(39);
  key(39);
  CHECK(caret(4));
  key(13);
  CHECK(d.source() == "**ab**\n**cd**" && caret(9) && e.history_bytes() == 5);
  CHECK(panes("Line 2 of 2: **cd**", "Line 2 of 2: cd") && placement("**cd**", 2));
  CHECK(win.dispatch_platform_event(TextInput{.text = "海"}) && d.source() == "**ab**\n**海cd**");
  key('Z', ctrl);
  key('Z', ctrl);
  CHECK(caret(4) && d.source() == "**abcd**" && !e.can_undo());
  // Shift+Enter and source editing deliberately retain raw byte semantics.
  key(13, shift);
  CHECK(d.source() == "**ab\ncd**" && caret(5));
  key('Z', ctrl);
  key(117);
  key(13);
  CHECK(!w.preview_active() && d.source() == "**ab\ncd**" && caret(5));
  key(117);

  constexpr Text before = "first\n> 009) [X] [**海👩🏽‍💻e\u0301岸**](notes/a(b).md)!\r\ntail";
  constexpr Text split = "first\n> 009) [X] [**海**](notes/a(b).md)\r\n> 010) [ ] [**岸**](notes/a(b).md)!\r\ntail";
  constexpr Text typed = "first\n> 009) [X] [**海**](notes/a(b).md)\r\n> 010) [ ] [**港岸**](notes/a(b).md)!\r\ntail";
  constexpr Text right = "> 010) [ ] [**岸**](notes/a(b).md)!";
  constexpr auto left = before.find("👩"), end = before.find("岸");
  for (bool reverse : {false, true}) {
    CHECK(e.reset(before));
    win.draw_frame();
    key(40);
    key(39);
    CHECK(caret(left));
    if (reverse) {
      key(39);
      key(39);
      CHECK(caret(end));
    }
    // Select exactly two graphemes using keys, not source indices.
    key(reverse ? 37 : 39, shift);
    key(reverse ? 37 : 39, shift);
    const auto selected = [&] { return e.anchor() == (reverse ? end : left) && e.head() == (reverse ? left : end); };
    CHECK(selected() && !e.can_undo());
    const auto rev = e.revision();
    CHECK(win.dispatch_platform_event(ImeComposition{.text = "pre"}));
    key(13);
    CHECK(w.composing() && selected() && e.revision() == rev && d.source() == before);
    key(27);
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
    CHECK(!w.composing() && selected() && !e.can_undo());
    key(13);
    CHECK(d.source() == split && caret(split.find("岸")) && e.revision() == rev + 1 && !e.can_redo());
    CHECK(panes("Line 3 of 4: > 010) [ ] [**岸**](notes/a(b).md)!", "Line 3 of 4: │ 010) ☐ 岸!"));
    CHECK(placement(right, right.find("岸")) && w.preview_has_destination());
    CHECK(win.dispatch_platform_event(ImeComposition{.text = "gang"}));
    CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "港"}));
    CHECK(d.source() == typed && caret(typed.find("岸")) && e.revision() == rev + 2);
    // The newly cloned link must resolve to its own address, not the
    // identical destination on the preceding line.
    key('P', both);
    const auto path = typed.rfind("notes/a(b).md");
    CHECK(e.anchor() == path && e.head() == path + Text("notes/a(b).md").size());
    CHECK(panes("Line 3 of 4: > 010) [ ] [**港岸**](notes/a(b).md)!", "Line 3 of 4: │ 010) ☐ 港岸!", false));
    key('Z', ctrl);
    CHECK(d.source() == split && caret(split.find("岸")));
    key('Z', ctrl);
    CHECK(selected() && !e.can_undo() && e.can_redo() && d.source() == before);
    CHECK(panes("Line 2 of 3: > 009) [X] [**海👩🏽‍💻e\u0301岸**](notes/a(b).md)!",
                "Line 2 of 3: │ 009) ☑ 海👩🏽‍💻e\u0301岸!", false));
    key(117);
    key('Y', ctrl);
    CHECK(d.source() == split && caret(split.find("岸")) && placement(right, right.find("岸")));
    key('Y', ctrl);
    CHECK(d.source() == typed && caret(typed.find("岸")) && !e.can_redo() && e.revision() == rev + 6);
  }
  // Do not turn one image into two external references. A refused break
  // must not fall through to a raw newline or invalidate the redo branch.
  CHECK(e.reset("![**海岸**](bay.png)"));
  win.draw_frame();
  key(39);
  const auto at = e.head();
  CHECK(caret(Text("![**海").size()) && win.dispatch_platform_event(TextInput{.text = "湾"}));
  key('Z', ctrl);
  const auto revision = e.revision();
  key(13);
  CHECK(caret(at) && d.source() == "![**海岸**](bay.png)" && e.revision() == revision && e.can_redo());
  CHECK(app.read_from_clipboard() == "untouched");
  return 0;
}

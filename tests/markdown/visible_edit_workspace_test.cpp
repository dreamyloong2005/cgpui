#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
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
  constexpr Text raw = "Q**海👩🏽‍💻**[e\u0301B](dir/(x))~~C~~D";
  constexpr Text shown = "Q海👩🏽‍💻e\u0301BCD";
  constexpr auto emoji = raw.find("👩"), close = raw.find("**["), accent_end = raw.find('B');
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(e.reset(raw) && app.write_to_clipboard("untouched"));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto caret = [&](std::size_t at) { return e.anchor() == at && e.head() == at; };
  const auto panes = [&](Text source, Text preview) {
    const auto frame = observer.latest(win);
    if (!frame || !w.preview_active() || d.source() != source) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    const auto row = d.line_at(e.head());
    const auto label = "Line " + std::to_string(row + 1) + " of " + std::to_string(d.line_count()) + ": ";
    return s != frame->nodes.end() && p != frame->nodes.end() && p->element_id &&
           p->element_id == frame->input.keyboard_focus_element_owner &&
           s->value == label + std::string(d.line(row)) && p->value == label + std::string(preview);
  };
  win.draw_frame();
  key(39);
  key(39);
  CHECK(!w.preview_active() && caret(2)); // raw caret between the two stars
  key(8);
  CHECK(d.source() == "Q*海👩🏽‍💻**[e\u0301B](dir/(x))~~C~~D" && caret(1));
  key('Z', ctrl);
  key(37);
  key(117);
  CHECK(panes(raw, shown) && caret(1) && !e.can_undo());
  const auto revision = e.revision();
  key(39);
  CHECK(caret(emoji));
  key(39);
  CHECK(caret(close));
  key(39, shift);
  CHECK(e.anchor() == close && e.head() == accent_end);
  key(37, shift);
  CHECK(caret(close)); // not the other source offset at the same visual stop
  key(39);
  key(37, shift);
  key(37, shift);
  CHECK(e.anchor() == accent_end && e.head() == emoji && e.revision() == revision && e.can_redo());

  // The same backwards gesture covers different byte ranges in the two
  // panes. The platform's IME surrounding text still refers to the source.
  PaintList list;
  bool placement = false;
  win.window().with_context([&](const WindowRuntimeContext& cx) {
    const auto& ime = cx.platform_window.state().ime_text_input_placement;
    placement = ime && ime->surrounding_text == raw && ime->selection_anchor == accent_end && ime->byte_offset == emoji;
    list.set_scale(cx.scale);
    w.paint(list, workbench_theme(cx.runtime.system_appearance()));
  });
  unsigned selections = 0;
  for (const auto& command : list.commands()) {
    if (command.kind != PaintCommandKind::text_selection) continue;
    const auto& selection = command.text_selection;
    const bool rich = selection.rect.origin.x > 560;
    CHECK(!selection.range.collapsed && selection.rect.size.width > 0);
    CHECK(selection.range.start == (rich ? shown.find("👩") : emoji));
    CHECK(selection.range.end == (rich ? shown.find('B') : accent_end));
    selections |= rich ? 2u : 1u;
  }
  CHECK(placement && selections == 3);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "wan"}));
  key(8);
  key(39);
  key(46);
  CHECK(w.composing() && e.anchor() == accent_end && e.head() == emoji && e.revision() == revision);
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  key(8);
  CHECK(panes("Q**海**[B](dir/(x))~~C~~D", "Q海BCD") && caret(e.head()));
  CHECK(e.revision() == revision + 1 && !e.can_redo());
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && d.source() == raw && e.anchor() == accent_end && e.head() == emoji && !e.can_undo());
  key(117);
  key('Y', ctrl);
  CHECK(panes("Q**海**[B](dir/(x))~~C~~D", "Q海BCD"));

  // Escaped punctuation and the synthetic image marker are not individual
  // stops. Delete the last alt glyph without exposing any hidden syntax.
  constexpr Text image = "x\\*![**港**](p.png)y";
  CHECK(e.reset(image));
  win.draw_frame();
  key(39);
  key(39);
  CHECK(caret(3) && panes(image, "x*[img] 港y"));
  key(37);
  CHECK(caret(1));
  key(46);
  CHECK(panes("x![**港**](p.png)y", "x[img] 港y"));
  key('Z', ctrl);
  key(39);
  key(46);
  CHECK(panes("x\\*y", "x*y"));
  key('Z', ctrl);
  CHECK(caret(3) && panes(image, "x*[img] 港y"));

  constexpr Text table = "a|b\r\n---|---\nL|a[**潮**](link)z";
  const auto at = table.find('[');
  CHECK(e.reset(table) && e.select(at, at));
  win.draw_frame();
  key(39, shift);
  CHECK(e.anchor() == at && e.head() == table.find("**]") && !e.table_range());
  key(46);
  CHECK(panes("a|b\r\n---|---\nL|az", "L │ az") && e.history_bytes() == Text("[**潮**](link)").size());
  key('Z', ctrl);
  CHECK(panes(table, "L │ a潮z") && e.anchor() == at && e.head() == table.find("**]"));
  CHECK(!e.can_undo() && app.read_from_clipboard() == "untouched");

  // The source interval includes either an opening pair or a closing
  // bracket and destination. Replace just one selected visible character.
  enum Action { type, compose, paste, cut, erase };
  for (bool reverse : {false, true}) {
    const Text before = reverse ? "a[bc](dir/(x))" : "a**bc**d";
    const auto anchor = reverse ? before.size() : 1;
    const auto head = reverse ? before.find('c') : before.find('b') + 1;
    const auto selected = [&] { return e.anchor() == anchor && e.head() == head; };
    CHECK(e.reset(before) && e.select(anchor, anchor));
    win.draw_frame();
    key(reverse ? 37 : 39, shift);
    CHECK(selected());
    key('C', ctrl);
    CHECK(selected() && app.read_from_clipboard() == (reverse ? "c" : "b"));
    for (auto action : {type, compose, paste, cut, erase}) {
      const auto rev = e.revision();
      const bool remove = action == cut || action == erase;
      const Text after = reverse ? (remove ? "a[b](dir/(x))" : "a[b海](dir/(x))")
                                 : (remove ? "a**c**d" : "a**海c**d");
      const Text visible = reverse ? (remove ? "ab" : "ab海") : (remove ? "acd" : "a海cd");
      if (action == type) {
        CHECK(win.dispatch_platform_event(TextInput{.text = "海"}));
      } else if (action == compose) {
        CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
        CHECK(w.composing() && selected() && e.revision() == rev && !e.can_undo());
        CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
      } else if (action == paste) {
        CHECK(app.write_to_clipboard("海"));
        key('V', ctrl);
      } else if (action == cut) {
        key('X', ctrl);
        CHECK(app.read_from_clipboard() == (reverse ? "c" : "b"));
      } else key(46);
      win.draw_frame();
      CHECK(!w.composing() && panes(after, visible) && e.revision() == rev + 1 && !e.can_redo());
      CHECK(caret(3 + (remove ? 0 : Text("海").size())) && e.history_bytes() == (remove ? 1 : 4));
      key('Z', ctrl);
      CHECK(selected() && panes(before, reverse ? "abc" : "abcd") && !e.can_undo() && e.can_redo());
    }
  }
  CHECK(e.reset("- **a**") && e.select(2, 2));
  win.draw_frame();
  key(39);
  key(13);
  CHECK(caret(10) && panes("- **a**\n- ", "• "));
  key('Z', ctrl);
  CHECK(caret(5) && panes("- **a**", "• a"));
  CHECK(e.reset("a**bc**d") && e.select(1, 1));
  win.draw_frame();
  key(39, shift);
  key(13);
  CHECK(caret(4) && panes("a\n**c**d", "cd"));
  key('Z', ctrl);
  CHECK(e.anchor() == 1 && e.head() == 4 && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 3}));
  CHECK(panes("a**c**d", "acd") && caret(3));
  key('Z', ctrl);
  CHECK(e.select(7, 7));
  CHECK(win.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 2}));
  CHECK(caret(7) && panes("a**bc**d", "abcd") && !e.can_undo() && e.can_redo());
  return 0;
}

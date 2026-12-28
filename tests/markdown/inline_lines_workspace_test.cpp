#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <optional>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  constexpr KeyboardModifiers both{.shift = true, .control = true}, cmd{.super = true};
  constexpr Text original = "North\r\n\t \n**海湾**\rSouth\nEnd";
  constexpr Text strong = "**North**\r\n\t \n**海湾**\r**South**\nEnd";
  constexpr Text plain = "North\r\n\t \n海湾\rSouth\nEnd";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(app.write_to_clipboard("untouched") && e.reset(original));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto panes = [&](Text raw, Text rich) {
    const auto frame = observer.latest(win);
    if (!frame) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (source == frame->nodes.end() || preview == frame->nodes.end()) return false;
    const auto focus = (w.preview_active() ? preview : source)->element_id;
    return focus && focus == frame->input.keyboard_focus_element_owner &&
           source->value == raw && preview->value == rich;
  };

  // Hit the end of the painted fourth row, then extend backwards to the
  // document start. Do not construct this cross-pane selection via select().
  win.draw_frame();
  PaintList list;
  w.paint(list, workbench_theme({}));
  std::optional<Point> south;
  for (const auto& item : list.commands()) {
    if (item.kind != PaintCommandKind::text || item.text.content != "South") continue;
    const auto& rect = item.text.bounds;
    if (rect.origin.x > 560)
      south = Point{rect.origin.x + rect.size.width - 1, rect.origin.y + 7};
  }
  CHECK(south);
  win.dispatch_pointer_button(MouseButton::left, true, *south);
  win.dispatch_pointer_button(MouseButton::left, false, *south);
  win.draw_frame();
  CHECK(w.preview_active() && e.head() == original.find("\nEnd") && e.anchor() == e.head());
  key(36, both); // Ctrl+Shift+Home
  const auto reverse = [&](Text expected) {
    return d.source() == expected && e.head() == expected.find("North") &&
           e.anchor() == expected.find("South") + 5;
  };
  CHECK(reverse(original) && panes("Line 1 of 5: North", "Line 1 of 5: North"));
  const auto revision = e.revision();
  const auto shortcuts = [&](bool repeat) {
    key('B', ctrl, repeat);
    key('I', ctrl, repeat);
    key('X', both, repeat);
  };
  shortcuts(true);
  CHECK(reverse(original) && e.revision() == revision && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  shortcuts(false);
  CHECK(w.composing() && reverse(original) && e.revision() == revision);
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  CHECK(!w.composing() && reverse(original) && e.revision() == revision && !e.can_undo());

  // The middle row was already bold. First enable bold uniformly, then
  // remove it from all three rows. Each action is exactly one transaction.
  key('B', ctrl);
  CHECK(reverse(strong) && e.revision() == revision + 1 && w.preview_active());
  CHECK(panes("Line 1 of 5: **North**", "Line 1 of 5: North"));
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && reverse(original) && !e.can_undo() && e.can_redo());
  CHECK(panes("Line 1 of 5: North", "Line 1 of 5: North"));
  key('Y', ctrl);
  CHECK(reverse(strong) && !e.can_redo());
  key('B', cmd);
  CHECK(reverse(plain) && panes("Line 1 of 5: North", "Line 1 of 5: North"));
  key(117);
  key('Z', ctrl);
  CHECK(w.preview_active() && reverse(strong));
  key('Z', ctrl);
  CHECK(reverse(original) && !e.can_undo());

  // Include the heading prefix and the last line break but no bytes from
  // Tail. Neither structural markers nor trailing horizontal space are text.
  constexpr Text blocks = "## Tide ### \r\n> north\t\n- [x] 👩‍💻   \r\nTail";
  constexpr Text strike = "## ~~Tide~~ ### \r\n> ~~north~~\t\n- [x] ~~👩‍💻~~   \r\nTail";
  CHECK(e.reset(blocks));
  win.draw_frame();
  for (int i = 0; i < 3; ++i) key(40, shift);
  const auto forward = [&](Text expected) {
    return d.source() == expected && !e.anchor() && e.head() == expected.find("Tail");
  };
  CHECK(forward(blocks));
  key('X', both);
  CHECK(forward(strike) && panes("Line 4 of 4: Tail", "Line 4 of 4: Tail"));
  key('X', both);
  CHECK(forward(blocks) && app.read_from_clipboard() == "untouched");

  // Neither endpoint is at a line edge. Only the selected bytes change.
  CHECK(e.reset("bay\nsea"));
  key(39);
  key(39);
  key(40, shift);
  CHECK(e.anchor() == 2 && e.head() == 6);
  key('I', ctrl);
  CHECK(d.source() == "ba*y*\n*se*a" && e.anchor() == 3 && e.head() == 9);
  CHECK(panes("Line 2 of 2: *se*a", "Line 2 of 2: sea"));
  key('I', ctrl);
  CHECK(d.source() == "bay\nsea" && e.anchor() == 2 && e.head() == 6);

  // A refused strike must not fall through to Cut or discard an existing redo.
  for (Text input : {"first\n~~~\ncode\n~~~\nlast", "first\n| A | B |\n| --- | --- |\n| x | y |\nlast"}) {
    CHECK(e.reset(input));
    win.draw_frame();
    key('A', ctrl);
    CHECK(win.dispatch_platform_event(TextInput{.text = "replacement"}));
    key('Z', ctrl);
    CHECK(e.can_redo() && !e.can_undo());
    const auto before = e.revision();
    for (int pane = 0; pane < 2; ++pane) {
      shortcuts(false);
      CHECK(e.revision() == before && d.source() == input && !e.anchor() && e.head() == input.size());
      CHECK(app.read_from_clipboard() == "untouched" && e.can_redo() && !e.can_undo());
      key(117);
    }
    key('Y', ctrl);
    CHECK(d.source() == "replacement" && !e.can_redo());
  }
  return 0;
}

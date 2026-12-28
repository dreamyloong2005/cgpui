#include "selection_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace selection_fixture;
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true}, shift{.shift = true};
  Rig t;
  auto& r = t.reader;
  FrameObserver observer(t.app);
  const auto description = [&] {
    const auto frame = observer.latest(t.win);
    if (!frame) return std::string{};
    const auto it = std::ranges::find(frame->nodes, "PDF reader", &NodeSample::name);
    return it == frame->nodes.end() ? std::string{} : it->value;
  };
  const auto pick = [&](unsigned key, KeyboardModifiers mods, std::string_view expected, unsigned page = 0) {
    t.key(key, mods);
    if (!t.settle()) return false;
    const auto s = r.status();
    return s.page == page && s.selection.phase == SelectionPhase::ready &&
           s.selection.bytes == expected.size() && r.selected_text() == expected && t.view.valid;
  };
  t.win.dispatch_window_focus(true);
  r.open("three");
  CHECK(t.update() && t.app.write_to_clipboard("old"));
  t.key('A', ctrl);
  CHECK(!t.log->reads && r.selected_text().empty());
  t.key('T');
  // The text layer is available even before a replacement texture is
  // painted. This must work without an existing cursor, too.
  r.request_upload();
  CHECK(!r.status().ready && r.status().selection.phase == SelectionPhase::idle);
  t.win.dispatch_keystroke({.key_code = 'A', .modifiers = ctrl});
  CHECK(r.status().selection.phase == SelectionPhase::loading);
  CHECK(t.update() && r.selected_text() == "A海🌊Z");
  t.key(27);
  CHECK(r.go_to(1) && !r.status().ready);
  t.win.dispatch_keystroke({.key_code = 39});
  CHECK(t.update() && r.selected_text() == "B" && r.status().page == 1);
  CHECK(r.go_to(0) && t.update());
  CHECK(pick(39, {}, "A") && t.view.marked(t.at(0)));
  CHECK(description().contains("box 1 of 4") && description().contains("Shift"));
  // A pending image upload does not invalidate the text cursor. Do
  // not swallow Select Page and leave the old single glyph copyable.
  r.request_upload();
  CHECK(!r.status().ready);
  t.win.dispatch_keystroke({.key_code = 'A', .modifiers = ctrl});
  CHECK(r.selected_text().empty() && r.status().selection.phase == SelectionPhase::loading);
  t.win.dispatch_keystroke({.key_code = 'C', .modifiers = ctrl});
  CHECK(t.app.read_from_clipboard() == "old" && t.update() && r.selected_text() == "A海🌊Z");
  CHECK(pick(36, shift, "A"));
  CHECK(pick(39, {}, "海") && !t.view.marked(t.at(0)));
  CHECK(pick(39, shift, "海🌊") && t.view.marked(t.at(1)) && t.view.marked(t.at(2)));
  CHECK(pick(37, shift, "海") && pick(37, shift, "A海"));
  CHECK(pick(35, shift, "海🌊Z") && pick(36, shift, "A海"));
  CHECK(pick('A', cmd, "A海🌊Z"));
  CHECK(pick(39, shift, "A海🌊Z\nB", 1) && t.view.marked(t.at(0)));
  CHECK(description().contains("pages 1-2") && description().contains("box 1 of 4"));
  CHECK(!description().contains("海") && !description().contains("🌊"));
  CHECK(pick(35, shift, "A海🌊Z\nB湾帆Y", 1));
  t.key('C', ctrl);
  CHECK(t.app.read_from_clipboard() == "A海🌊Z\nB湾帆Y");
  CHECK(pick(34, shift, "A海🌊Z\nB湾帆Y\nC岛灯X", 2));
  CHECK(pick(34, shift, "A海🌊Z\nB湾帆Y\nC岛灯X", 2));
  t.key(27);
  CHECK(r.selected_text().empty() && t.view.marks.empty());
  CHECK(pick(37, shift, "X", 2));
  CHECK(pick(33, shift, "B湾帆Y\nC岛灯X", 1));
  CHECK(pick(37, shift, "Z\nB湾帆Y\nC岛灯X"));
  t.key('C', cmd);
  CHECK(t.app.read_from_clipboard() == r.selected_text());

  // Direction is independent of page order. Keep the original mouse
  // anchor when taking over a reverse drag with Shift.
  CHECK(t.drag(t.at(3), t.at(1)) && r.selected_text() == "海🌊Z");
  CHECK(pick(39, shift, "🌊Z") && pick(37, shift, "海🌊Z"));
  CHECK(pick(39, {}, "🌊") && pick(39, shift, "🌊Z"));
  t.key(34);
  CHECK(t.settle() && r.status().page == 1 && r.selected_text().empty());
  t.key(27);
  t.key('T');
  t.key(39);
  CHECK(t.settle() && r.status().page == 2 && !r.status().selection.enabled);

  // Keyboard targets may be offscreen at first. Reveal the active end,
  // not the first merged highlight, in both reading modes and all turns.
  t.key('T');
  CHECK(r.go_to(0) && r.zoom_by(12));
  for (bool continuous : {false, true}) {
    r.set_continuous(continuous);
    for (int angle = 0; angle < 360; angle += 90) {
      CHECK(t.update() && r.status().rotation == angle);
      CHECK(pick('A', ctrl, "A海🌊Z") && t.view.marked(t.at(3)));
      CHECK(pick(36, shift, "A") && t.view.marked(t.at(0)));
      CHECK(pick(34, shift, "A海🌊Z\nB湾帆Y", 1) && t.view.marked(t.at(3)));
      CHECK(r.go_to(0));
      r.rotate();
    }
  }
  CHECK(!t.log->violated && !t.win.input_state().pointer_captured);
  return 0;
}

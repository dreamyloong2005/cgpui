#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, both{.shift = true, .control = true};
  constexpr Text original = "intro\n- [x] **海湾**\r\n009) [ ] map\r- [ ] tail";
  constexpr Text indented = "intro\n  - [x] **海湾**\r\n  009) [ ] map\r- [ ] tail";
  constexpr Text quoted = "intro\n>   - [x] **海湾**\r\n>   009) [ ] map\r- [ ] tail";
  constexpr Text flipped = "intro\n>   - [ ] **海湾**\r\n>   009) [x] map\r- [ ] tail";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  // A backwards selection includes the CR after map but not the next task.
  CHECK(e.reset(original) && e.select(d.line_start(3), original.find("海")));
  const auto selected = [&](Text expected) {
    return d.source() == expected && e.anchor() == expected.find("- [ ] tail") &&
           e.head() == expected.find("海");
  };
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
    return source != frame->nodes.end() && preview != frame->nodes.end() &&
           source->value == raw && preview->value == rich;
  };
  const auto commands = [&](bool repeat) {
    key('J', ctrl, repeat);
    key('K', ctrl, repeat);
    key('T', both, repeat);
  };
  win.draw_frame();
  commands(false);
  CHECK(!w.preview_active() && selected(original) && !e.can_undo());
  key(9); // Tab is focus traversal, not a Markdown edit.
  CHECK(w.preview_active() && selected(original) && !e.can_undo());
  commands(true);
  CHECK(selected(original) && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  commands(false);
  key(13, ctrl);
  CHECK(w.composing() && selected(original) && !e.can_undo());
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  CHECK(!w.composing() && selected(original) && !e.can_undo());

  key('J', ctrl);
  CHECK(selected(indented) && panes("Line 2 of 4:   - [x] **海湾**", "Line 2 of 4:   ☑ 海湾"));
  key('K', ctrl);
  CHECK(selected(quoted) && panes("Line 2 of 4: >   - [x] **海湾**", "Line 2 of 4: │   ☑ 海湾"));
  key('T', both);
  CHECK(selected(flipped) && panes("Line 2 of 4: >   - [ ] **海湾**", "Line 2 of 4: │   ☐ 海湾"));
  key(117); // Undo the three transactions in source and replay in preview.
  key('Z', ctrl);
  CHECK(!w.preview_active() && selected(quoted));
  key('Z', ctrl);
  CHECK(selected(indented));
  key('Z', ctrl);
  CHECK(selected(original) && !e.can_undo());
  key(117);
  for (int i = 0; i < 3; ++i) key('Y', ctrl);
  CHECK(w.preview_active() && selected(flipped) && !e.can_redo());
  key(13, ctrl);
  CHECK(selected(quoted));
  key('K', both, true);
  key('J', both, true);
  CHECK(selected(quoted));
  key('K', both);
  CHECK(selected(indented));
  key('J', both);
  CHECK(selected(original));

  // Nested quotes, list numbering, and task state must all survive a split.
  CHECK(e.reset("> > 009) [x] 港湾"));
  key(35);
  key(13);
  CHECK(d.source() == "> > 009) [x] 港湾\n> > 010) [ ] " && e.head() == d.source().size());
  CHECK(panes("Line 2 of 2: > > 010) [ ] ", "Line 2 of 2: │ │ 010) ☐ "));
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "chao"}));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "潮"}));
  CHECK(d.line(1) == "> > 010) [ ] 潮");
  key('Z', ctrl);
  key('Z', ctrl);
  CHECK(d.source() == "> > 009) [x] 港湾" && !e.can_undo());

  constexpr Text example = "> ~~~cpp\n# tail";
  CHECK(e.reset(example) && e.select(2, 2) && !e.remove_block_prefix());
  key(8);
  CHECK(d.source() == example && !e.can_undo());

  constexpr Text table = "| A | B |\n| --- | --- |\n| 1 | 2 |";
  CHECK(e.reset(table) && e.find("A"));
  key(39, both);
  key(40, both);
  const auto range = e.table_range();
  CHECK(range && e.copy_table_range() == "A\tB\n1\t2");
  commands(false);
  key('J', both);
  key('K', both);
  CHECK(e.table_range() == range && d.source() == table && !e.can_undo());
  return 0;
}

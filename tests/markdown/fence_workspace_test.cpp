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
  constexpr KeyboardModifiers cmd_shift{.shift = true, .super = true};
  constexpr Text original = "intro\n**海湾**\n- [x] map\ntail";
  constexpr Text fenced = "intro\n```\n**海湾**\n- [x] map\n```\ntail";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  // Both endpoints are inside the selected lines. Wrap the complete lines
  // but keep the same backwards selection, including its UTF-8 endpoints.
  CHECK(e.reset(original) && e.select(original.find("map") + 2, original.find("湾")));
  const auto selected = [&](Text expected) {
    return d.source() == expected && e.anchor() == expected.find("map") + 2 &&
           e.head() == expected.find("湾");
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
  win.draw_frame();
  key('G', both);
  CHECK(!w.preview_active() && selected(original) && !e.can_undo());
  CHECK(panes("Line 2 of 4: **海湾**", "Line 2 of 4: 海湾"));
  key(117); // F6
  key('G', ctrl);
  key('G', both, true);
  CHECK(w.preview_active() && selected(original) && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "wan"}));
  key('G', both);
  CHECK(w.composing() && selected(original) && !e.can_undo());
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  CHECK(!w.composing() && selected(original) && !e.can_undo());

  key('G', both);
  CHECK(selected(fenced) && e.can_undo() && !e.can_redo());
  CHECK(panes("Line 3 of 6: **海湾**", "Line 3 of 6: **海湾**"));
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && selected(original) && !e.can_undo() && e.can_redo());
  CHECK(panes("Line 2 of 4: **海湾**", "Line 2 of 4: 海湾"));
  key(117);
  key('Y', ctrl);
  CHECK(w.preview_active() && selected(fenced) && !e.can_redo());
  key('G', cmd_shift);
  CHECK(selected(original) && panes("Line 2 of 4: **海湾**", "Line 2 of 4: 海湾"));
  key('Z', ctrl);
  CHECK(selected(fenced));
  key('Y', ctrl);
  CHECK(selected(original) && !e.can_redo());

  constexpr Text table = "| A | B |\n| --- | --- |\n| 1 | 2 |";
  CHECK(e.reset(table) && e.find("A"));
  key(39, both);
  key(40, both);
  const auto range = e.table_range();
  CHECK(range && e.copy_table_range() == "A\tB\n1\t2");
  key('G', both);
  CHECK(e.table_range() == range && d.source() == table && !e.can_undo());
  return 0;
}

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, both{.shift = true, .control = true};
  constexpr KeyboardModifiers cmd_shift{.shift = true, .super = true};
  constexpr Text original = "intro\r\n## **海湾**\n \t\rMap [tide](path)\r\n# End";
  constexpr Text changed = "intro\r\n### **海湾**\n \t\r### Map [tide](path)\r\n# End";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  // A reverse selection ends exactly at the next heading. Keep its marker
  // untouched and the other endpoint inside a UTF-8 word with hidden markup.
  CHECK(e.reset(original) && e.select(original.find("# End"), original.find("湾")));
  const auto selected = [&](Text expected) {
    return d.source() == expected && e.anchor() == expected.find("# End") && e.head() == expected.find("湾");
  };
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto node = [&](Text name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto panes = [&](Text raw, Text rich) {
    return node("Markdown source").value == raw && node("Markdown preview").value == rich;
  };
  win.draw_frame();
  key('H', both);
  CHECK(!w.preview_active() && !w.search_open() && selected(original) && !e.can_undo());
  CHECK(panes("Line 2 of 5: ## **海湾**", "Line 2 of 5: 海湾"));
  key(117); // F6
  key('H', both, true);
  CHECK(w.preview_active() && !w.search_open() && selected(original) && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "wan"}));
  key('H', both);
  CHECK(w.composing() && selected(original) && !e.can_undo());
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  CHECK(!w.composing() && selected(original) && !e.can_undo());

  key('H', both);
  CHECK(w.preview_active() && selected(changed) && e.can_undo() && !e.can_redo());
  CHECK(panes("Line 2 of 5: ### **海湾**", "Line 2 of 5: 海湾"));
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && selected(original) && !e.can_undo() && e.can_redo());
  CHECK(panes("Line 2 of 5: ## **海湾**", "Line 2 of 5: 海湾"));
  key(117);
  key('Y', ctrl);
  CHECK(w.preview_active() && selected(changed) && !e.can_redo());

  // Skip leading blanks, choose the first nonblank line (not the head),
  // and track both selection endpoints through a complete level cycle.
  constexpr Text mixed = " \t\nSea\n## Port";
  CHECK(e.reset(mixed) && e.select(0, mixed.find("Port") + 2));
  for (unsigned level = 1; level <= 7; ++level) {
    key('H', cmd_shift);
    const auto prefix = level == 7 ? std::string{} : std::string(level, '#') + " ";
    const auto expected = " \t\n" + prefix + "Sea\n" + prefix + "Port";
    CHECK(d.source() == expected && !e.anchor() && e.head() == expected.find("Port") + 2);
    CHECK(panes("Line 3 of 3: " + prefix + "Port", "Line 3 of 3: Port"));
    PaintList list;
    w.paint(list, workbench_theme({}));
    bool rendered = false;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || cmd.text.content != "Port" ||
          cmd.text.bounds.origin.x < 560) continue;
      CHECK(cmd.text.font_size == (level == 7 ? 14 : 20 - level));
      rendered = true;
    }
    CHECK(rendered);
  }
  CHECK(e.reset("find") && e.select(0, 4));
  key('H', ctrl);
  const auto replacement = node("Markdown replacement").element_id;
  CHECK(w.search_open() && replacement && win.input_state().keyboard_focus_element_owner == replacement);
  key('H', both);
  CHECK(w.search_open() && d.source() == "find" && !e.can_undo());
  CHECK(win.dispatch_platform_event(TextInput{"map"}));
  key(13);
  key(27);
  CHECK(!w.search_open() && w.preview_active() && d.source() == "map");
  key('Z', ctrl);
  CHECK(d.source() == "find" && !e.can_undo());

  for (Text input : {" \n\t", "plain\n- list", "# title\n> quote", "plain\n~~~\ncode\n~~~"}) {
    CHECK(e.reset(input) && e.select(input.size(), 0));
    key('H', both);
    CHECK(d.source() == input && !e.can_undo() && e.anchor() == input.size() && !e.head());
  }
  constexpr Text table = "| A | B |\n| --- | --- |\n| 1 | 2 |";
  CHECK(e.reset(table) && e.find("A"));
  key('H', both);
  CHECK(e.table_cell() && d.source() == table && !e.can_undo());
  key(39, both);
  key(40, both);
  const auto range = e.table_range();
  CHECK(range && e.copy_table_range() == "A\tB\n1\t2");
  key('H', both);
  CHECK(e.table_range() == range && d.source() == table && !e.can_undo());
  return 0;
}

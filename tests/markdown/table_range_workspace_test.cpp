#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  const std::string original =
      "| A | B | C |\r\n"
      "| :--- | ---: | --- |\r\n"
      "| 1 | **x** | 3 |\r\n"
      "| 4 |   | 6 |";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(e.reset(original));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, bool control = false, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = control}});
    win.draw_frame();
  };
  std::map<std::string, Point> hits;
  std::vector<Rect> source, preview;
  const auto inspect = [&] {
    hits.clear();
    source.clear();
    preview.clear();
    PaintList list;
    w.paint(list, workbench_theme({}));
    for (const auto& cmd : list.commands()) {
      if (cmd.kind == PaintCommandKind::text_selection) {
        const auto box = cmd.text_selection.rect;
        (box.origin.x > 560 ? preview : source).push_back(box);
      } else if (cmd.kind == PaintCommandKind::text && cmd.text.bounds.origin.x > 560) {
        const auto p = cmd.text.bounds.origin;
        hits[cmd.text.content] = {p.x + 1, p.y + 7};
      }
    }
  };
  win.draw_frame();
  CHECK(e.find("A"));
  key(117); // F6
  key(39, true, true);
  key(40, true, true);
  const auto first = e.table_range();
  CHECK(w.preview_active() && first == markdown::TableRange{0, 0, 0, 1, 1});
  CHECK(!e.can_undo() && d.source() == original && !w.projected_lines());
  const auto frame = observer.latest(win);
  CHECK(frame && std::ranges::count_if(frame->nodes, [](const auto& node) {
    return node.value.contains("[Cells 1:1 to 2:2]");
  }) == 2);
  inspect();
  CHECK(preview.size() == 4 && source.size() == 2 && hits.contains("A") && hits.contains("x"));
  CHECK(contains(preview.front(), hits.at("A")) && contains(preview.back(), hits.at("x")));
  CHECK(source.back().origin.y - source.front().origin.y == 54); // Skip the delimiter.
  key('C', true, true); // Align the active column, keep all four cells.
  inspect();
  CHECK(e.table_range() == first && d.line(1) == "| :--- | :---: | --- |");
  CHECK(preview.size() == 4 && source.size() == 2);
  key('C', true);
  CHECK(app.read_from_clipboard() == "A\tB\n1\t**x**");
  key('Z', true);
  CHECK(e.table_range() == first && d.source() == original);

  CHECK(app.write_to_clipboard("a\tb\nc"));
  key('V', true);
  CHECK(d.source() == original && !e.can_undo() && e.table_range() == first);
  CHECK(app.write_to_clipboard("海\t🌊\r\nx|y\tend\r\n"));
  key('V', true);
  CHECK(e.table_range() == first && e.copy_table_range() == "海\t🌊\nx\\|y\tend");
  CHECK(d.line(1) == "| :--- | ---: | --- |" && d.line(3) == "| 4 |   | 6 |");
  key('Z', true);
  CHECK(!e.can_undo() && e.table_range() == first && d.source() == original);
  key('Y', true);
  CHECK(e.table_range() == first && e.copy_table_range() == "海\t🌊\nx\\|y\tend");
  key('Z', true);
  key('X', true);
  CHECK(app.read_from_clipboard() == "A\tB\n1\t**x**" && e.copy_table_range() == "\t\n\t");
  inspect();
  CHECK(preview.size() == 4 && std::ranges::all_of(preview, [](Rect r) { return r.size.width > 0; }));
  key('Z', true);
  key(46);
  CHECK(e.copy_table_range() == "\t\n\t");
  key('Z', true);
  key(27);
  CHECK(!e.table_range() && d.source() == original);

  // A double-click starts cell capture. Drag backwards through a blank
  // cell, using the projected text positions instead of guessed columns.
  inspect();
  CHECK(hits.contains("6") && hits.contains("x"));
  CHECK(win.dispatch_platform_event(PointerButton{.button = MouseButton::left, .pressed = true,
                                                  .click_count = 2, .position = hits.at("6")}));
  CHECK(win.input_state().pointer_captured && e.copy_table_range() == "6");
  win.dispatch_pointer_move(hits.at("x"));
  win.dispatch_pointer_button(MouseButton::left, false, hits.at("x"));
  win.draw_frame();
  CHECK(!win.input_state().pointer_captured && e.table_range() == markdown::TableRange{0, 2, 2, 1, 1});
  CHECK(e.copy_table_range() == "**x**\t3\n\t6");
  key(8);
  CHECK(e.copy_table_range() == "\t\n\t");
  key('Z', true);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  key(39, true, true);
  key('V', true);
  key(46);
  CHECK(!e.table_range() && w.composing() && d.source() == original);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
  CHECK(d.line(2) == "| 1 | 海 | 3 |" && d.line(3) == "| 4 |   | 6 |");
  key('Z', true);
  CHECK(e.find("1") && app.write_to_clipboard("a\tb\nc\td"));
  key('V', true); // Start at one ordinary cell, without selecting a range first.
  CHECK(e.copy_table_range() == "a\tb\nc\td");
  key(117);
  CHECK(!w.preview_active() && !e.table_range());
  key('Z', true);
  CHECK(d.source() == original && !e.table_range());
  key('Y', true);
  CHECK(!e.table_range());
  key('C', true);
  CHECK(app.read_from_clipboard() == "d"); // Only the active source field.
  key(117);
  key(37, true, true);
  CHECK(e.table_range());
  key('F', true);
  CHECK(w.search_open() && !e.table_range());
  key(27);
  CHECK(!w.search_open());
  return 0;
}

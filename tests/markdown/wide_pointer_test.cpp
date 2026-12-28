#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  const std::string long_row(24'000, 'W');
  CHECK(e.reset(long_row + "\nlast"));
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code});
    win.draw_frame();
  };
  win.draw_frame();
  key(35);
  CHECK(e.head() == long_row.size());
  // Press and release with a repaint in between must target the same
  // source byte. Do not pan the clicked glyph away from the pointer.
  win.dispatch_pointer_button(MouseButton::left, true, {734, 137});
  win.draw_frame();
  const auto clicked = e.head();
  win.dispatch_pointer_button(MouseButton::left, false, {734, 137});
  win.draw_frame();
  CHECK(w.preview_active() && clicked > 23000 && clicked < long_row.size());
  const auto stable = e.anchor() == clicked && e.head() == clicked;
  std::cout << "click=" << clicked << " release=" << e.head() << std::endl;
  key(35);
  key(40);
  key(36);
  CHECK(e.head() == d.line_start(1));
  PaintList list;
  w.paint(list, workbench_theme({}));
  int visible = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text || cmd.text.content != "last" || !cmd.clip_rect) continue;
    if (contains(*cmd.clip_rect, cmd.text.bounds.origin)) ++visible;
  }
  std::cout << "visible=" << visible << std::endl;
  CHECK(stable && visible == 2);

  const auto table = "A | B\n---|---\n| short | x |\n| middle | " + long_row + " |\n| tail | z |";
  CHECK(e.reset(table));
  win.draw_frame();
  CHECK(win.dispatch_platform_event(PointerButton{.button = MouseButton::left, .pressed = true,
                                                  .click_count = 2, .position = {591, 191}}));
  win.draw_frame();
  CHECK(e.table_range());
  win.dispatch_pointer_button(MouseButton::left, false, {591, 218});
  win.draw_frame();
  CHECK(e.copy_table_range() == "short\nmiddle");
  list.clear();
  w.paint(list, workbench_theme({}));
  int strips = 0;
  for (const auto& cmd : list.commands())
    if (cmd.kind == PaintCommandKind::text_selection && cmd.text_selection.rect.size.width > 0) ++strips;
  CHECK(strips == 4);
  key(46);
  // One-column TSV terminates an empty final field with an extra LF.
  CHECK(e.copy_table_range() == "\n\n" && d.line(4) == "| tail | z |" && d.line(3).contains(long_row));
  CHECK(e.undo() && d.source() == table);
  return 0;
}

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  FrameObserver observer(app);
  auto win = app.open_window(WindowOptions{}.size(1120, 720), lab::markdown::make_markdown());
  auto& scene = *win.root_view_as<lab::markdown::Scene>();
  auto& w = scene.workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  const auto key = [&](unsigned code, bool control = false, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = control}});
    win.draw_frame();
  };
  const auto send = [&](PlatformEvent event) {
    // Dispatch presents the invalidated view synchronously. Drawing a
    // second time here would only measure the idle cache hit.
    return win.dispatch_platform_event(event);
  };
  win.draw_frame();
  CHECK(scene.ready && d.blocks().size() == 10000 && w.visible_lines() < 25);
  CHECK(observer.latest(win)->nodes.size() < 8);
  const std::string original(d.source());
  const auto tail = d.blocks().back();
  for (int i = 0; i < 10; ++i) {
    key(117);
    CHECK(w.preview_active() == !(i % 2) && !w.projected_lines());
  }
  CHECK(!e.can_undo() && d.source() == original);
  key(39);
  key(39);
  CHECK(e.head() == 2);
  CHECK(send(ImeComposition{.text = "hai"}) && w.composing() && !e.can_undo());
  key(13);
  CHECK(w.composing() && d.source() == original);
  CHECK(send(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海🌊"}));
  CHECK(!w.composing() && e.history_bytes() == 7 && d.source().starts_with("# 海🌊North"));
  CHECK(w.projected_lines() == 1 && d.parsed_blocks() <= 2 && d.blocks().back().id == tail.id);
  key(117);
  key('Z', true);
  CHECK(w.preview_active() && d.source() == original && !e.can_undo());
  key('Y', true);
  key(8);
  CHECK(d.source().starts_with("# 海North"));
  key('Z', true);
  key('Z', true);
  CHECK(d.source() == original);
  CHECK(send(ImeComposition{.text = "x"}));
  key(27);
  CHECK(!w.composing());
  CHECK(send(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(d.source() == original && !e.can_undo());
  key(35, true);
  CHECK(e.head() == original.size() && w.first_line() + w.visible_lines() == d.line_count());
  key(36, true);
  CHECK(!w.first_line() && !e.head());
  CHECK(send(PointerScrolled{.delta = {0, -1}, .position = {700, 190}}));
  CHECK(w.first_line() == 3 && w.projected_lines() == 3);
  key(36, true);
  CHECK(!w.first_line());
  // The first preview glyph is after the hidden heading marker.
  win.dispatch_pointer_button(MouseButton::left, true, {571, 137});
  win.dispatch_pointer_button(MouseButton::left, false, {571, 137});
  win.draw_frame();
  CHECK(w.preview_active() && e.head() == 2);
  CHECK(send(TextInput{.text = "潮"}));
  CHECK(d.source().starts_with("# 潮North"));
  key('Z', true);
  CHECK(e.select(2, 7));
  key('B', true);
  CHECK(d.source().starts_with("# **North**"));
  key('Z', true);
  CHECK(d.source() == original);

  CHECK(w.preview_active() && e.find("Photograph"));
  key(13, true, true);
  CHECK(d.source() == original);
  key(117);
  key(13, true, true);
  CHECK(!w.preview_active() && d.source() == original);
  key(13, true);
  CHECK(d.line(7).starts_with("- [x] Photograph"));
  key('Z', true);
  key(117);
  CHECK(d.source() == original);

  // Preview table commands act on the same source selection and history.
  CHECK(w.preview_active() && e.find("Depth") && e.select(e.anchor(), e.anchor()));
  key('E', true, true);
  const auto selected = [&] { return d.source().substr(e.anchor(), e.head() - e.anchor()); };
  CHECK(selected() == "Depth");
  key(39, true);
  CHECK(selected() == "Visibility");
  key(39, true);
  CHECK(selected() == "East pier"); // Skip the alignment row.
  key(37, true);
  CHECK(selected() == "Visibility");
  key(39, true);
  CHECK(send(ImeComposition{.text = "hai"}));
  key(13, true, true);
  key(46, true, true);
  key(8, true, true);
  CHECK(w.composing() && d.source() == original && selected() == "East pier");
  key(27);
  CHECK(send(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  key(117);
  CHECK(!w.preview_active());
  key(13, true, true);
  key(46, true, true);
  key(8, true, true);
  CHECK(d.source() == original && selected() == "East pier");
  key(117);
  CHECK(send(KeyboardKey{.key_code = 13, .modifiers = {.shift = true, .control = true}}));
  CHECK(d.line(9) == "Station |   | Depth | Visibility" && w.projected_lines() == 4);
  CHECK(send(TextInput{.text = "海"}));
  CHECK(d.line(11) == "East pier | 海  | 3.4 m | Clear");
  key(46, true, true);
  CHECK(d.source() == original && selected() == "3.4 m");
  CHECK(send(KeyboardKey{.key_code = 46, .modifiers = {.shift = true, .control = true}, .repeated = true}));
  CHECK(d.source() == original);
  key(8, true, true);
  CHECK(d.line(11) == "South buoy | 8.1 m | Haze" && selected() == "8.1 m");
  key(117);
  for (int i = 0; i < 4; ++i) key('Z', true);
  CHECK(d.source() == original && selected() == "East pier" && !e.can_undo());
  key(117);
  CHECK(e.reset("# Test\r\n\r\n😀 é אבג\r\n"));
  key(35);
  key(13);
  CHECK(d.source().starts_with("# Test\r\n\r\n\r\n"));
  key('Z', true);
  CHECK(e.head() == 6);
  key(39);
  CHECK(e.head() == 8);
  key(39);
  key(39);
  CHECK(e.head() == 14);
  key(39, false, true);
  key(39, false, true);
  CHECK(e.head() == 18);
  const auto dark = workbench_theme({.mode = SystemAppearanceMode::dark});
  CHECK(!w.layout({}, {2}, dark));
  CHECK(w.layout({{}, {600, 320}}, {2}, dark));
  CHECK(w.projected_lines() == d.line_count());
  PaintList list;
  list.set_scale({2});
  w.paint(list, dark);
  CHECK(!list.commands().empty() && list.image_uploads().empty());
  // The empty line still occupies a row and can own the caret in either
  // pane. It has no glyphs to submit to the renderer.
  CHECK(e.reset("one\n\nthree") && e.select(4, 4));
  for (int pane = 0; pane < 2; ++pane) {
    key(117);
    list.clear();
    w.paint(list, dark);
    CHECK(w.visible_lines() == 3);
    CHECK(std::ranges::count(list.commands(), PaintCommandKind::text_caret, &PaintCommand::kind) == 1);
    CHECK(std::ranges::count(list.commands(), PaintCommandKind::text, &PaintCommand::kind) == 4);
    for (const auto& command : list.commands())
      CHECK(command.kind != PaintCommandKind::text || !command.text.content.empty());
  }
  return 0;
}

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true};
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  constexpr KeyboardModifiers cmd{.shift = true, .super = true};
  constexpr Text raw = "# [**潮汐** 圖](tide(a).md)![*图* 例](图.png)\r\n"
                       "A | B\n---|---\n[x](file) | `[fake](a)`";
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(1120, 720), lab::markdown::make_markdown());
  auto& w = win.root_view_as<lab::markdown::Scene>()->workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto selected = [&](Text value, bool reverse = false) {
    const auto at = raw.find(value), end = at + value.size();
    return w.preview_active() && e.anchor() == (reverse ? end : at) && e.head() == (reverse ? at : end);
  };
  const auto pos = raw.find("潮汐"), end = pos + Text("潮汐").size();
  CHECK(e.reset(raw) && e.select(end, pos));
  win.draw_frame();
  key('N', both);
  CHECK(!w.preview_active() && e.anchor() == end && e.head() == pos);
  key(117);
  key('N', both, true);
  CHECK(selected("潮汐", true));
  key('N', both);
  CHECK(selected("**潮汐** 圖", true) && !e.can_undo() && doc.source() == raw);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  key('N', both);
  CHECK(w.composing() && selected("**潮汐** 圖", true) && doc.source() == raw);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海🌊"}));
  CHECK(doc.source().starts_with("# [海🌊](tide(a).md)!") && !w.composing());
  key('Z', ctrl);
  CHECK(selected("**潮汐** 圖", true) && e.can_redo() && doc.source() == raw);
  const auto image = raw.find("![");
  CHECK(e.select(image, image));
  key('N', cmd);
  CHECK(selected("*图* 例") && e.can_redo());
  key('P', both);
  CHECK(!w.preview_active() && e.head() == raw.find("图.png") + Text("图.png").size());
  key(117);
  key('N', both);
  CHECK(selected("*图* 例") && e.can_redo());
  const auto cell = raw.find("x]");
  CHECK(e.select(cell, cell) && e.select_table_cell() && e.extend_table_range(0, 1));
  key('N', both);
  CHECK(e.table_range() && doc.source() == raw);
  CHECK(e.select(cell, cell));
  key('N', both);
  CHECK(selected("x") && e.can_redo());
  const auto fake = raw.find("fake");
  CHECK(e.select(fake, fake));
  key('N', both);
  CHECK(e.anchor() == fake && e.head() == fake && e.can_redo());
  // Unselectable endpoints must not advertise a shortcut that would
  // split a combining sequence or a joiner on the edge of the URL.
  for (const Text invalid : {"[a](\u0301x)", "[a](x\u200d)"}) {
    CHECK(e.reset(invalid) && e.select(1, 1));
    win.draw_frame();
    CHECK(!w.preview_has_destination());
    key('P', both);
    CHECK(w.preview_active() && e.head() == 1 && e.anchor() == 1);
    key('N', both);
    CHECK(e.anchor() == 1 && e.head() == 2 && !e.can_undo());
  }
  for (const Text invalid : {"[\u0301a](ok)", "[a\u200d](ok)"}) {
    CHECK(e.reset(invalid) && e.select(0, 0));
    win.draw_frame();
    CHECK(!w.preview_has_label() && w.preview_has_destination());
    key('N', both);
    CHECK(w.preview_active() && !e.anchor() && !e.head() && !e.can_undo());
  }
  CHECK(e.reset("[one](a)[two](b)") && e.select(1, 11));
  win.draw_frame();
  CHECK(!w.preview_has_label() && !w.preview_has_destination());
  key('N', both);
  CHECK(e.anchor() == 1 && e.head() == 11 && !e.can_undo());
  return 0;
}

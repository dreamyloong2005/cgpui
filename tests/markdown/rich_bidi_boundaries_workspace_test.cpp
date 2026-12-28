#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;

bool exercise() {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& work = scene->workspace;
  auto& e = work.editor();
  CHECK(e.reset("A\r\nאב\n\nB"));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  const auto key = [&](unsigned code, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift}});
    win.draw_frame();
  };
  const auto at = [&](std::size_t pos) { return e.head() == pos && e.anchor() == pos; };
  const auto x = [&] {
    float value = -1;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      if (ime && ime->candidate_rect && ime->byte_offset == e.head() - e.document().line_start(
          e.document().line_at(e.head()))) value = ime->candidate_rect->origin.x;
    });
    return value;
  };
  win.draw_frame();
  for (bool rich : {false, true}) {
    if (rich) key(117);
    CHECK(work.preview_active() == rich && at(0));
    for (std::size_t pos : {1, 7, 5, 3, 8, 9, 10}) { key(39); CHECK(at(pos)); }
    key(39);
    CHECK(at(10));
    for (std::size_t pos : {9, 8, 3, 5, 7, 1, 0}) { key(37); CHECK(at(pos)); }
    key(37);
    CHECK(at(0) && !e.can_undo());
  }

  // The header's right edge enters the first body field, not the rule.
  constexpr Text table = "X|אב\n---|---\nגד|Y";
  CHECK(e.reset(table) && e.select(1, 1));
  const auto header = table.find("אב"), body = table.find("גד");
  for (std::size_t pos : {header + 4, header + 2, header, body + 4, body + 2, body, body + 5}) {
    key(39);
    CHECK(at(pos) && !e.table_range());
  }
  key(37);
  CHECK(at(body));
  key(37);
  CHECK(at(body + 2));

  // F6 can land inside a projected grapheme. It is not a line edge.
  key(117);
  constexpr Text joined = "x**e**\u0301yאב\nZ";
  CHECK(e.reset(joined) && e.select(4, 4));
  key(117);
  key(39);
  CHECK(at(joined.find('y')));

  // Shift back across a hard break restores the actual source anchor,
  // not the visually identical stop before hidden closing delimiters.
  constexpr Text marked = "**LאבגR**\r\nQ";
  CHECK(e.reset(marked));
  key(35);
  const auto end = marked.find('\r');
  CHECK(at(end));
  key(39, true);
  CHECK(e.anchor() == end && e.head() == end + 2);
  key(37, true);
  CHECK(at(end));

  // Generated markers do not own editable stops.
  constexpr Text image = "L![Q](x)אבגR";
  CHECK(e.reset(image));
  key(39);
  CHECK(at(1));
  key(39);
  CHECK(at(image.find(']')));
  constexpr Text task = "- [x] LאבגR";
  CHECK(e.reset(task));
  key(39);
  CHECK(at(task.find('L') + 1));

  // Selecting an entire RTL run with two coincident endpoints must
  // collapse to the outside of the ink, not a fixed logical endpoint.
  for (bool right : {false, true}) {
    CHECK(e.reset("LאבגR"));
    key(39);
    const auto left = x();
    key(39, true);
    CHECK(left > 640 && e.anchor() == 1 && e.head() == 7 && std::abs(x() - left) < .05F);
    key(right ? 39 : 37);
    CHECK(right ? at(1) && x() > left + 1 : at(7) && std::abs(x() - left) < .05F);
  }

  // Enter the same *styled* side with the mouse and with the keyboard.
  for (Text prefix : {Text{}, Text{"H|K\n---|---:\n1|"}}) {
    const auto source = std::string(prefix) + "**L**אבגR";
    CHECK(e.reset(source) && e.select(prefix.size(), prefix.size()));
    key(39);
    CHECK(at(prefix.size() + 3));
    PaintList list;
    work.paint(list, workbench_theme({}));
    bool clicked = false;
    for (const auto& cmd : list.commands()) {
      const auto& t = cmd.text;
      if (cmd.kind != PaintCommandKind::text || t.content != "LאבגR" || t.glyphs.empty()) continue;
      const auto& glyph = t.glyphs.front();
      const Point p{glyph.origin.x + glyph.advance * .75F, t.bounds.origin.y + 7};
      win.dispatch_pointer_button(MouseButton::left, true, p);
      win.dispatch_pointer_button(MouseButton::left, false, p);
      win.draw_frame();
      clicked = true;
    }
    CHECK(clicked && at(prefix.size() + 3));
    CHECK(win.dispatch_platform_event(TextInput{.text = "X"}));
    CHECK(e.document().source() == std::string(prefix) + "**LX**אבגR");
  }
  return true;
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    if (!exercise()) return 1;
  }
  set_default_text_shaping_backend(saved);
  return 0;
}

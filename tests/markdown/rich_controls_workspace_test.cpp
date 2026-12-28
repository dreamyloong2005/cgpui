#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;

bool modifier_stop() {
  markdown::Editor editor;
  constexpr Text word = "A\u2067🏻B";
  for (bool rich : {false, true}) {
    CHECK(editor.reset(word) && editor.select(1, 1));
    CHECK(rich ? editor.move_visible(1, true) : editor.move(1, true));
    CHECK(editor.anchor() == 1 && editor.head() == 4);
    CHECK(rich ? editor.erase_visible(1) : editor.erase_forward());
    CHECK(editor.document().source() == "A🏻B" && editor.head() == 5);
    CHECK(editor.undo() && editor.document().source() == word && editor.head() == 4);
    CHECK(editor.select(4, 4) && editor.move(-1) && editor.head() == 1);
  }
  return true;
}

constexpr Text source = "A\u202e(**B23C**)\u202cX", label = "A\u202e(B23C)\u202cX";
constexpr Text cut = "A\u202e(**BC**)\u202cX";
constexpr auto start = source.find("23");
bool close_x(float x, float y) { return std::abs(x - y) < .05F; }

// RLO covers a font change. Inspect the actual paint list: the glyphs
// retain logical offsets B23C but must occupy adjacent cells C32B.
struct Cells { float left, middle, right, y; };

bool cells(const PaintList& list, Text text, Cells& out) {
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text || cmd.text.content != text) continue;
    const auto& draw = cmd.text;
    CHECK((draw.bounds.origin.x > 640) == (text == label));
    CHECK(draw.rich_text_runs.empty() == (text == source));
    auto pos = text.find("B23C");
    int count = 0;
    float edge = 0;
    for (const auto& glyph : draw.glyphs) {
      const auto at = glyph.key.byte_offset;
      if (at < pos || at >= pos + 4) continue;
      CHECK(at == pos + count && glyph.key.text == text.substr(at, 1) && glyph.advance > 0);
      if (count) CHECK(close_x(glyph.origin.x + glyph.advance, edge));
      edge = glyph.origin.x;
      if (!count) out.right = edge;
      if (count == 1) out.middle = edge;
      if (count == 2) out.left = edge;
      ++count;
    }
    out.y = draw.bounds.origin.y + 7;
    return count == 4;
  }
  return false;
}

bool exercise(bool rich, bool reverse) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  CHECK(e.reset(source));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  PaintList list;
  std::optional<ImeTextInputPlacement> ime;
  const auto draw = [&] {
    win.draw_frame();
    list.clear();
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
  };
  draw();
  Cells plain{}, preview{};
  CHECK(cells(list, source, plain) && cells(list, label, preview));
  const auto& x = rich ? preview : plain;
  const Point first{x.right + .2F * (x.middle - x.right), x.y};
  const Point last{x.left + .2F * (x.middle - x.left), x.y};
  win.dispatch_pointer_button(MouseButton::left, true, reverse ? last : first);
  win.dispatch_pointer_move(reverse ? first : last);
  win.dispatch_pointer_button(MouseButton::left, false, reverse ? first : last);
  draw();
  const auto anchor = start + (reverse ? 2 : 0), head = start + (reverse ? 0 : 2);
  CHECK(w.preview_active() == rich && e.anchor() == anchor && e.head() == head);
  CHECK(ime && ime->candidate_rect && ime->surrounding_text == source);
  CHECK(ime->selection_anchor == anchor && ime->byte_offset == head);
  CHECK(close_x(ime->candidate_rect->origin.x, reverse ? x.right : x.left));
  int selections = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text_selection) continue;
    const auto& rect = cmd.text_selection.rect;
    const auto& c = rect.origin.x > 640 ? preview : plain;
    CHECK(close_x(rect.origin.x, c.left) && close_x(rect.size.width, c.right - c.left));
    ++selections;
  }
  CHECK(selections == 2);
  const auto key = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.control = true}});
    draw();
  };
  key('X');
  CHECK(app.read_from_clipboard() == "23" && e.document().source() == cut);
  key('Z');
  CHECK(e.document().source() == source && e.anchor() == anchor && e.head() == head);
  CHECK(cells(list, source, plain) && cells(list, label, preview));
  return true;
}
} // namespace

int main() {
  if (!modifier_stop()) return 2;
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (bool rich : {false, true}) for (bool reverse : {false, true})
      if (!exercise(rich, reverse)) {
        std::cerr << "rich=" << rich << " reverse=" << reverse << " backend=" << int(backend) << '\n';
        return 1;
      }
  }
  return 0;
}

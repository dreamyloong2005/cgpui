#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool exercise(bool rich) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  std::string text{"L"};
  for (int i = 0; i < 2400; ++i) text += "א";
  const auto far = text.size();
  text += 'R';
  CHECK(e.reset(text));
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
  const auto key = [&](unsigned code) { win.dispatch_keystroke({.key_code = code}); };
  const auto click = [&](bool left) {
    const auto slice = w.source_window();
    CHECK(slice && (left ? !slice->begin : slice->end == text.size()));
    const auto raw = text.substr(slice->begin, slice->end - slice->begin);
    std::optional<Point> hit;
    float expected = 0;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || cmd.text.content != raw || !cmd.clip_rect ||
          (cmd.clip_rect->origin.x > 640) != rich) continue;
      CHECK(!cmd.text.glyphs.empty());
      const auto& g = left ? cmd.text.glyphs.front() : cmd.text.glyphs.back();
      CHECK(g.key.text == (left ? "L" : "R") && g.advance > 0);
      expected = g.origin.x + (left ? g.advance : 0);
      hit = Point{expected + (left ? -.25F : .25F) * g.advance, cmd.text.bounds.origin.y + 7};
      CHECK(contains(*cmd.clip_rect, *hit));
    }
    CHECK(hit);
    win.dispatch_pointer_button(MouseButton::left, true, *hit);
    draw();
    win.dispatch_pointer_button(MouseButton::left, false, *hit);
    draw();
    CHECK(e.head() == (left ? 1 : far) && e.anchor() == e.head() && w.preview_active() == rich);
    CHECK(ime && ime->candidate_rect && std::abs(ime->candidate_rect->origin.x - expected) < .1F);
    return true;
  };
  draw();
  CHECK(click(true));
  key(39);
  CHECK(e.head() == far);
  key(35); // End: pan to R, not the trailing edge of the RTL run.
  draw();
  CHECK(click(false));
  key(37);
  CHECK(e.head() == 1);

  // Two neighbouring graphemes each fit, but not together. A change of
  // affinity without a change of byte must invalidate the previous slice.
  std::string a{"L"}, b{"א"};
  for (int i = 0; i < 1300; ++i) { a += "\u0301"; b += "\u05b0"; }
  CHECK(e.reset(a + b + "R"));
  draw();
  key(39);
  draw();
  CHECK(e.head() == a.size() && ime && ime->surrounding_text == a && ime->byte_offset == a.size());
  key(117); // F6 resets affinity to downstream at the very same source byte.
  draw();
  CHECK(e.head() == a.size() && ime && ime->surrounding_text == b + "R" && !ime->byte_offset);
  CHECK(w.preview_active() != rich && !e.can_undo());
  return true;
}
} // namespace

int main() {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  return exercise(false) && exercise(true) ? 0 : 1;
}

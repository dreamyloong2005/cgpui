#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
bool close_x(float a, float b) { return std::abs(a - b) < .1F; }

struct Stop { Point hit; float x; };
using Stops = std::array<Stop, 2>;

// Both overrides are outside the slice. Read logical keys and visual
// advances directly from paint, without reusing the bidi or hit helpers.
bool stops(const PaintList& list, std::string_view text, bool rich, bool rtl,
           std::size_t first, std::size_t last, Stops& out) {
  for (const auto& cmd : list.commands()) {
    const auto& p = cmd.text;
    if (cmd.kind != PaintCommandKind::text || p.content != text) continue;
    CHECK(cmd.clip_rect);
    if ((cmd.clip_rect->origin.x > 640) != rich) continue;
    CHECK(p.lines.size() == 1 && p.rich_text_runs.empty() && p.glyphs.size() == text.size());
    float edge = 0;
    for (std::size_t i = 0; i < p.glyphs.size(); ++i) {
      const auto& g = p.glyphs[i];
      CHECK(g.key.glyph_index == i && g.key.byte_offset == i && g.key.text == text.substr(i, 1));
      CHECK(g.advance > 0);
      const auto x = g.origin.x + (rtl ? g.advance : 0);
      if (i) CHECK(close_x(x, edge));
      edge = g.origin.x + (rtl ? 0 : g.advance);
      if (i != first && i != last) continue;
      const Point hit{x + (edge - x) * .25F, p.bounds.origin.y + 7};
      CHECK(contains(*cmd.clip_rect, hit));
      out[i == last] = {hit, x};
    }
    return true;
  }
  return false;
}

bool exercise() {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  auto raw = "\u202e" + std::string(8192, 'W') + "\u202c";
  raw.replace(raw.size() / 2 - 8, 16, "1234567812345678");
  const auto source = "# Test\r\n" + raw;
  CHECK(e.reset(source));
  const auto base = e.document().line_start(1), middle = base + raw.size() / 2;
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
  std::string bytes;
  const auto phase = [&](bool rtl) {
    CHECK(e.select(middle, middle));
    draw();
    const auto slice = w.source_window();
    CHECK(slice && slice->begin > 3 && slice->end < raw.size() - 3 && slice->line_bytes == raw.size());
    const auto at = base + slice->begin;
    const auto text = e.document().line(1).substr(slice->begin, slice->end - slice->begin);
    CHECK(text.size() <= 3840 && middle >= at + 8 && middle + 8 <= at + text.size());
    if (bytes.empty()) bytes = text;
    CHECK(bytes == text);
    // Select to the left of the initial (right-panned) caret in either direction.
    const auto mid = middle - at;
    const auto first = rtl ? mid + 3 : mid - 7, last = first + 4;
    std::array<Stops, 2> panes{};
    for (bool rich : {false, true})
      CHECK(stops(list, bytes, rich, rtl, first, last, panes[rich]));

    for (bool rich : {false, true}) {
      const auto& from = panes[rich][rich];
      const auto& to = panes[rich][!rich];
      const auto anchor = rich ? last : first, head = rich ? first : last;
      win.dispatch_pointer_button(MouseButton::left, true, from.hit);
      CHECK(e.anchor() == at + anchor && e.head() == at + anchor);
      win.dispatch_pointer_move(to.hit);
      win.dispatch_pointer_button(MouseButton::left, false, to.hit);
      draw();
      CHECK(w.preview_active() == rich && e.anchor() == at + anchor && e.head() == at + head);
      CHECK(ime && ime->candidate_rect && ime->surrounding_text == bytes);
      CHECK(ime->selection_anchor == anchor && ime->byte_offset == head);
      CHECK(close_x(ime->candidate_rect->origin.x, to.x));
      std::array<int, 2> selections{};
      int carets = 0;
      for (const auto& cmd : list.commands()) {
        if (cmd.kind == PaintCommandKind::text_selection) {
          const auto& s = cmd.text_selection;
          const bool right = s.rect.origin.x > 640;
          const auto& cells = panes[right];
          CHECK(!s.range.collapsed && s.range.start == first && s.range.end == last);
          CHECK(close_x(s.rect.origin.x, std::min(cells[0].x, cells[1].x)));
          CHECK(close_x(s.rect.size.width, std::abs(cells[0].x - cells[1].x)));
          ++selections[right];
        } else if (cmd.kind == PaintCommandKind::text_caret) {
          CHECK(cmd.text_caret.byte_offset == head && close_x(cmd.text_caret.rect.origin.x, to.x));
          ++carets;
        }
      }
      CHECK(selections[0] == 1 && selections[1] == 1 && carets == 1);
    }
    return true;
  };
  CHECK(phase(true));
  // Change only the off-screen prefix. Neither a warm projection nor a
  // paint cache keyed by the same slice bytes may retain the old order.
  CHECK(e.select(base, base + 3) && e.replace("\u202d") && phase(false));
  CHECK(e.undo() && e.document().source() == source && phase(true));
  CHECK(e.redo() && phase(false));
  return true;
}
} // namespace

int main() {
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    if (!exercise()) {
      std::cerr << "backend=" << int(backend) << '\n';
      return 1;
    }
  }
  return 0;
}

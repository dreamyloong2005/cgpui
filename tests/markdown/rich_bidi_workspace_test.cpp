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
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
bool close_x(float a, float b) { return std::abs(a - b) < .05F; }

// Logical L, Alef, Bet, Gimel. Derive the expected pen edges from advances
// alone, independently of the visual layout, hit testing and caret helpers.
struct Edges {
  std::size_t offset;
  float l, gimel, bet, alef, right, y;
};

bool edges(const PaintList& list, Text label, bool rich, Edges& out) {
  for (const auto& cmd : list.commands()) {
    const auto& p = cmd.text;
    if (cmd.kind != PaintCommandKind::text || p.content != label) continue;
    CHECK(p.lines.size() == 1 && (p.bounds.origin.x > 640) == rich);
    CHECK(p.rich_text_runs.empty() != rich);
    const auto pos = label.find('L');
    float x = p.bounds.origin.x;
    std::size_t i = 0;
    while (i < p.glyphs.size() && p.glyphs[i].key.byte_offset < pos) x += p.glyphs[i++].advance;
    CHECK(i + 3 < p.glyphs.size());
    for (std::size_t j = 0; j < 4; ++j) {
      const auto& g = p.glyphs[i + j];
      CHECK(g.key.glyph_index == i + j && g.key.byte_offset == pos + (j ? 2 * j - 1 : 0));
      CHECK(g.advance > 0);
    }
    const auto left = x + p.glyphs[i].advance;
    const auto bet = left + p.glyphs[i + 3].advance, alef = bet + p.glyphs[i + 2].advance;
    out = {pos, x, left, bet, alef, alef + p.glyphs[i + 1].advance, p.bounds.origin.y + 7};
    CHECK(close_x(p.glyphs[i + 3].origin.x, left) && close_x(p.glyphs[i + 2].origin.x, bet));
    CHECK(close_x(p.glyphs[i + 1].origin.x, alef));
    return true;
  }
  return false;
}

// Selecting L + Alef excludes the intervening visual Gimel and Bet.
// Selecting the complete RTL span covers it even if both carets coincide.
bool selection(const PaintList& list, const Edges& x, bool split) {
  int first = 0, last = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text_selection) continue;
    const auto& s = cmd.text_selection;
    const auto left = s.rect.origin.x, right = left + s.rect.size.width;
    if ((left > 640) != (x.l > 640)) continue;
    CHECK(!s.range.collapsed && s.range.start < s.range.end);
    CHECK(s.range.start >= x.offset + !split && s.range.end <= x.offset + (split ? 3 : 7));
    if (split && close_x(left, x.l) && close_x(right, x.gimel)) ++first;
    else if (close_x(left, split ? x.alef : x.gimel) && close_x(right, x.right)) ++last;
    else return false;
  }
  return first == (split ? 1 : 0) && last == 1;
}

bool exercise(bool table, bool terminal) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const Text label = terminal ? "AL\u05d0\u05d1\u05d2" : "L\u05d0\u05d1\u05d2R";
  const auto source = std::string(table ? "H|Wide heading\n---|---:\n1|" : "") +
                      (terminal ? "**A**L\u05d0\u05d1\u05d2" : "**L\u05d0\u05d1\u05d2R**");
  CHECK(e.reset(source));
  const auto raw = e.document().line(e.document().line_count() - 1);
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
  Edges plain{}, preview{};
  CHECK(edges(list, raw, false, plain) && edges(list, label, true, preview));
  for (bool rich : {false, true}) {
    const auto& x = rich ? preview : plain;
    struct Stop { float hit; std::size_t byte; float caret; };
    const Stop l{x.l + (x.gimel - x.l) * .25F, 0, x.l};
    const Stop a{x.right - (x.right - x.alef) * .25F, 1, x.right};
    const Stop b{x.alef + (x.right - x.alef) * .25F, 3, x.alef};
    const Stop g{x.bet - (x.bet - x.gimel) * .25F, 5, x.bet};
    const Stop end{x.gimel + (x.bet - x.gimel) * .25F, 7, x.gimel};
    const auto pointer = [&](Stop from, Stop to) {
      win.dispatch_pointer_button(MouseButton::left, true, {from.hit, x.y});
      if (from.byte != to.byte) win.dispatch_pointer_move({to.hit, x.y});
      win.dispatch_pointer_button(MouseButton::left, false, {to.hit, x.y});
      draw();
      const auto at = source.find('L');
      CHECK(w.preview_active() == rich && e.anchor() == at + from.byte && e.head() == at + to.byte);
      CHECK(ime && ime->candidate_rect && ime->surrounding_text == raw);
      CHECK(ime->selection_anchor == plain.offset + from.byte && ime->byte_offset == plain.offset + to.byte);
      CHECK(close_x(ime->rect.origin.x, to.caret) && close_x(ime->candidate_rect->origin.x, to.caret));
      int carets = 0;
      for (const auto& cmd : list.commands()) {
        if (from.byte == to.byte) CHECK(cmd.kind != PaintCommandKind::text_selection);
        if (cmd.kind != PaintCommandKind::text_caret) continue;
        CHECK(cmd.text_caret.byte_offset == x.offset + to.byte && close_x(cmd.text_caret.rect.origin.x, to.caret));
        ++carets;
      }
      return carets == 1;
    };
    for (const auto stop : {a, b, g, end}) CHECK(pointer(stop, stop));
    for (bool reverse : {false, true}) {
      CHECK(pointer(reverse ? b : l, reverse ? l : b));
      CHECK(selection(list, plain, true) && selection(list, preview, true));
      CHECK(pointer(reverse ? end : a, reverse ? a : end));
      CHECK(selection(list, plain, false) && selection(list, preview, false));
    }
  }
  return e.document().source() == source && !e.can_undo() && !e.table_range();
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (bool table : {false, true}) for (bool terminal : {false, true})
      if (!exercise(table, terminal)) {
        std::cerr << "table=" << table << " terminal=" << terminal << " backend=" << int(backend) << '\n';
        return 1;
      }
  }
  set_default_text_shaping_backend(saved);
  std::cout << "markdown bidi: 64 clicks, 64 directed drags, both panes and aligned cells\n";
  return 0;
}

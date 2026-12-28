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
constexpr std::string_view label = "L\u05d0\u05d1\u05d2R";
bool close_x(float a, float b) { return std::abs(a - b) < .05F; }

// L, Gimel, Bet, Alef, R. At each direction change two different bytes
// share an edge. Inside the run each shared edge is just one stop.
constexpr std::size_t bytes[]{0, 1, 7, 5, 3, 1, 7, 8};
struct Path { float x[8], y; };

bool path(const PaintList& list, std::string_view text, Path& out) {
  for (const auto& cmd : list.commands()) {
    const auto& p = cmd.text;
    if (cmd.kind != PaintCommandKind::text || p.content != text) continue;
    CHECK(p.lines.size() == 1 && (p.bounds.origin.x > 640) == (text == label));
    CHECK(p.rich_text_runs.empty() == (text != label));
    const auto pos = text.find('L');
    float x = p.bounds.origin.x;
    std::size_t i = 0;
    while (i < p.glyphs.size() && p.glyphs[i].key.byte_offset < pos) x += p.glyphs[i++].advance;
    CHECK(i + 4 < p.glyphs.size());
    for (std::size_t j = 0; j < 5; ++j) {
      const auto& g = p.glyphs[i + j];
      CHECK(g.key.glyph_index == i + j && g.key.byte_offset == pos + (j ? 2 * j - 1 : 0));
      CHECK(g.advance > 0);
    }
    const float l = x + p.glyphs[i].advance, g = l + p.glyphs[i + 3].advance;
    const float b = g + p.glyphs[i + 2].advance, a = b + p.glyphs[i + 1].advance;
    out = {{x, l, l, g, b, a, a, a + p.glyphs[i + 4].advance}, p.bounds.origin.y + 7};
    return true;
  }
  return false;
}

bool exercise(bool table, bool rich) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto source = std::string(table ? "H|Wide heading\n---|---:\n1|" : "") + "**L\u05d0\u05d1\u05d2R**";
  CHECK(e.reset(source));
  const std::string raw(e.document().line(e.document().line_count() - 1));
  const auto base = source.find('L'), local = raw.find('L');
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
  Path p{};
  CHECK(path(list, rich ? label : std::string_view(raw), p));
  const auto at = [&](int anchor, int head) {
    CHECK(w.preview_active() == rich && !e.table_range());
    CHECK(e.anchor() == base + bytes[anchor] && e.head() == base + bytes[head]);
    CHECK(ime && ime->candidate_rect && ime->surrounding_text == raw);
    CHECK(ime->selection_anchor == local + bytes[anchor] && ime->byte_offset == local + bytes[head]);
    CHECK(close_x(ime->rect.origin.x, p.x[head]) && close_x(ime->candidate_rect->origin.x, p.x[head]));
    int carets = 0, selections = 0;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind == PaintCommandKind::text_selection) ++selections;
      if (cmd.kind != PaintCommandKind::text_caret) continue;
      CHECK(cmd.text_caret.byte_offset == (rich ? 0 : local) + bytes[head]);
      CHECK(close_x(cmd.text_caret.rect.origin.x, p.x[head]));
      ++carets;
    }
    return carets == 1 && (selections > 0) == (bytes[anchor] != bytes[head]);
  };
  const auto click = [&](int stop, int toward) {
    const Point hit{p.x[stop] + .25F * (p.x[toward] - p.x[stop]), p.y};
    win.dispatch_pointer_button(MouseButton::left, true, hit);
    win.dispatch_pointer_button(MouseButton::left, false, hit);
    draw();
    return at(stop, stop);
  };
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    draw();
  };
  CHECK(click(1, 0) && click(5, 4)); // Same source byte, opposite visual edges.
  CHECK(click(2, 3) && click(6, 7));
  CHECK(click(0, 1));
  for (bool extend : {false, true}) {
    for (int i = 1; i <= 7; ++i) {
      key(39, {.shift = extend});
      CHECK(at(extend ? 0 : i, i));
    }
    for (int i = 6; i >= 0; --i) {
      key(37, {.shift = extend});
      CHECK(at(extend ? 0 : i, i));
    }
  }
  CHECK(!e.can_undo() && click(1, 0));
  for (int i = 2; i <= 5; ++i) {
    key(39, {.shift = true});
    CHECK(at(1, i)); // At 5 we reach the anchor byte on its other visual edge.
  }
  for (int i = 4; i >= 2; --i) {
    key(37, {.shift = true});
    CHECK(at(1, i));
  }
  // Nonempty selection despite coincident caret positions.
  key('X', {.control = true});
  CHECK(app.read_from_clipboard() == label.substr(1, 6));
  CHECK(e.document().source() == std::string(source).erase(base + 1, 6));
  key('Z', {.control = true});
  CHECK(e.document().source() == source && !e.can_undo() && at(1, 6)); // Default affinity after undo.
  if (rich && table) {
    key(37, {.control = true});
    CHECK(e.anchor() == base - local && e.head() == base - local + 1 && !e.table_range());
    key(39, {.shift = true, .control = true});
    CHECK(e.table_range() == markdown::TableRange{0, 1, 0, 1, 1});
  }
  return true;
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (bool table : {false, true}) for (bool rich : {false, true})
      if (!exercise(table, rich)) {
        std::cerr << "table=" << table << " rich=" << rich << " backend=" << int(backend) << '\n';
        return 1;
      }
  }
  set_default_text_shaping_backend(saved);
  return 0;
}

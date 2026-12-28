#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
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

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
constexpr Text markup = "Calm **MMMMMMMM** *Wind* ***Tide*** end";
constexpr Text preview_label = "Calm MMMMMMMM Wind Tide end";
constexpr auto left = preview_label.find("Wind") + 1, right = preview_label.find("Tide") + 2;
bool near_x(float x, float y) { return std::abs(x - y) < 0.05F; }

// Compare against independent, single-font shapes. A color or an italic
// attribute alone must not pass if the glyphs still use the regular face.
bool glyphs(const TextPaint& p, bool styled) {
  if (p.lines.size() != 1 || p.glyphs.empty()) return false;
  const auto plain = measure_text(p.content, p.font, p.font_size, p.scale);
  if (!styled || plain.shape_run.used_backend == TextShapingBackend::deterministic_fallback) {
    const auto expected = text_glyph_paint_metadata(plain.shape_run);
    if (p.glyphs.size() != expected.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i)
      if (p.glyphs[i].key != expected[i].key || !near_x(p.glyphs[i].advance, expected[i].advance)) return false;
    return near_x(p.lines.front().size.width, plain.logical_size.width);
  }
  std::size_t offset = 0, index = 0;
  float width = 0;
  struct Piece { Text text; bool bold = false, italic = false; };
  for (const Piece piece : {Piece{"Calm "}, {"MMMMMMMM", true}, {" "}, {"Wind", false, true},
                            {" "}, {"Tide", true, true}, {" end"}}) {
    auto font = p.font;
    if (piece.bold) font.weight = font_weight_bold;
    if (piece.italic) font.style = FontStyle::italic;
    const auto m = measure_text(piece.text, font, p.font_size, p.scale);
    for (auto g : text_glyph_paint_metadata(m.shape_run)) {
      g.key.glyph_index = index;
      g.key.byte_offset += offset;
      if (index >= p.glyphs.size() || p.glyphs[index].key != g.key ||
          !near_x(p.glyphs[index].advance, g.advance)) return false;
      ++index;
    }
    width += m.logical_size.width;
    offset += piece.text.size();
  }
  return index == p.glyphs.size() && near_x(width, p.lines.front().size.width);
}

float edge(const TextMeasurement& m, std::size_t byte) {
  float x = 0;
  for (const auto& column : m.grapheme_columns)
    if (column.byte_end <= byte) x += column.advance;
  return x;
}

const TextPaint* text(const PaintList& list, Text value) {
  for (const auto& c : list.commands())
    if (c.kind == PaintCommandKind::text && c.text.content == value) return &c.text;
  return nullptr;
}
} // namespace

int main() {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  WorkbenchTheme theme;
  PaintList list;
  std::optional<ImeTextInputPlacement> ime;
  const auto draw = [&] {
    win.draw_frame();
    list.clear();
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      theme = workbench_theme(cx.runtime.system_appearance());
      list.set_scale(cx.scale);
    });
    w.paint(list, theme);
  };
  const auto caret = [&](std::size_t byte, float x, std::optional<float> composition_start = {}) {
    for (const auto& c : list.commands()) {
      if (c.kind != PaintCommandKind::text_caret) continue;
      return c.text_caret.byte_offset == byte && near_x(c.text_caret.rect.origin.x, x) &&
             ime && ime->candidate_rect && near_x(ime->rect.origin.x, composition_start.value_or(x)) &&
             near_x(ime->candidate_rect->origin.x, x);
    }
    return false;
  };
  const auto selected = [&](float x, float end) {
    for (const auto& c : list.commands()) {
      if (c.kind != PaintCommandKind::text_selection || c.text_selection.rect.origin.x < 640) continue;
      const auto& s = c.text_selection;
      return s.range.start == left && s.range.end == right && !s.range.collapsed &&
             near_x(s.rect.origin.x, x) && near_x(s.rect.size.width, end - x);
    }
    return false;
  };
  const auto saved = default_text_shaping_backend();
  struct Example { Text before, after; float size; };
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (const Example row : {Example{"", "", 14}, {"## ", " ###", 18}, {"A|B\n---|---:\n1|", "", 14}}) {
      const auto source = std::string(row.before).append(markup).append(row.after);
      CHECK(e.reset(source));
      draw();
      const auto* raw = text(list, e.document().line(e.document().line_count() - 1));
      CHECK(raw && raw->rich_text_runs.empty() && glyphs(*raw, false));
      const auto* p = text(list, preview_label);
      CHECK(p && p->font_size == row.size && p->rich_text_runs.size() == 7 && glyphs(*p, true));
      const auto m = measure_rich_text(preview_label, p->rich_text_runs, theme.font, row.size, p->scale);
      const Point a{p->bounds.origin.x + edge(m, left), p->bounds.origin.y + 7};
      const Point b{p->bounds.origin.x + edge(m, right), a.y};
      for (bool reverse : {false, true}) {
        win.dispatch_pointer_button(MouseButton::left, true, reverse ? b : a);
        win.dispatch_pointer_move(reverse ? a : b);
        win.dispatch_pointer_button(MouseButton::left, false, reverse ? a : b);
        draw();
        const auto lo = source.find("Wind") + 1, hi = source.find("Tide") + 2;
        CHECK(w.preview_active() && e.anchor() == (reverse ? hi : lo) && e.head() == (reverse ? lo : hi));
        CHECK(selected(a.x, b.x) && caret(reverse ? left : right, reverse ? a.x : b.x));
      }

      // The regular-face draft anchors the composition at the start of
      // the replacement. Only the painted caret and candidate move.
      const auto draft = std::string(preview_label).replace(left, right - left, "bay");
      std::optional<float> start;
      for (const int cursor : {2, 1}) {
        CHECK(win.dispatch_platform_event(ImeComposition{
            .text = "bay", .preedit_cursor_begin = cursor, .preedit_cursor_end = cursor}));
        draw();
        const auto* t = text(list, draft);
        CHECK(w.composing() && t && t->rich_text_runs.empty() && glyphs(*t, false));
        const auto plain = measure_text(draft, theme.font, row.size, t->scale);
        const auto origin = t->bounds.origin.x;
        if (!start) start = origin + edge(plain, left);
        CHECK(near_x(*start, origin + edge(plain, left)));
        CHECK(caret(left + cursor, origin + edge(plain, left + cursor), start));
      }
      CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
      draw();
      CHECK(!w.composing() && !e.can_undo() && e.document().source() == source);
      CHECK(text(list, preview_label) && glyphs(*text(list, preview_label), true) && selected(a.x, b.x) && caret(left, a.x));
    }
    // The editor treats a base and its skin tone as one stop, including
    // when the renderer gives each scalar a separate advance.
    for (Text prefix : {Text{}, Text{"A|B\n---|---:\n1|"}}) for (auto tail : {"Q", "אבג"}) {
      CHECK(e.reset(std::string(prefix) + "P**👋🏽" + tail + "**"));
      draw();
      const auto* p = text(list, std::string("P👋🏽") + tail);
      CHECK(p);
      const auto m = measure_rich_text(p->content, p->rich_text_runs, theme.font, 14, p->scale);
      const auto before = p->bounds.origin.x + edge(m, 1), after = p->bounds.origin.x + edge(m, 9);
      const auto y = p->bounds.origin.y + 7;
      CHECK(after > before);
      for (const auto fraction : {.4F, .6F}) {
        const Point where{before + (after - before) * fraction, y};
        win.dispatch_pointer_button(MouseButton::left, true, where);
        win.dispatch_pointer_button(MouseButton::left, false, where);
        draw();
        const bool start = fraction < .5F;
        CHECK(e.head() == prefix.size() + (start ? 3 : 11) && e.anchor() == e.head());
        // A hit on the emoji stays at its trailing edge even before an RTL run.
        CHECK(caret(start ? 1 : 9, start ? before : after));
      }
    }
  }
  set_default_text_shaping_backend(saved);
  return 0;
}

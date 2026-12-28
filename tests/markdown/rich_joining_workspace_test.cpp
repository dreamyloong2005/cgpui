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
constexpr Text beh = "ب", word = "ببب";
constexpr auto left = beh.size(), right = 2 * left;
bool near_x(float a, float b) { return std::abs(a - b) < .05F; }

const TextPaint* find_text(const PaintList& list, Text value) {
  for (const auto& c : list.commands())
    if (c.kind == PaintCommandKind::text && c.text.content == value) return &c.text;
  return nullptr;
}

// Keep the context intact in each reference, then take the initial and
// final beh from the regular face and the medial beh from the styled face.
// Neither the reference nor the selection width uses measure_rich_text.
bool check_glyphs(const TextPaint& p, Text marker, float& selected, bool& contextual) {
  if (p.lines.size() != 1 || p.glyphs.empty()) return false;
  const auto base = shape_text(p.content, p.font, p.font_size, p.scale);
  const auto regular = text_glyph_paint_metadata(base);
  auto expected = regular;
  if (!marker.empty()) {
    if (p.rich_text_runs.size() != 3 || p.content != word) return false;
    const auto& middle = p.rich_text_runs[1];
    if (middle.byte_start != left || middle.byte_end != right) return false;
    auto font = p.font;
    if (marker.size() >= 2) font.weight = font_weight_bold;
    if (marker.size() != 2) font.style = FontStyle::italic;
    if (middle.attributes.font_weight.value_or(p.font.weight) != font.weight ||
        middle.attributes.font_style.value_or(p.font.style) != font.style) return false;
    if (base.used_backend != TextShapingBackend::deterministic_fallback) {
      const auto full = shape_text(word, font, p.font_size, p.scale);
      if (full.used_backend != base.used_backend) return false;
      const auto styled = text_glyph_paint_metadata(full);
      const auto isolated = shape_text(beh, font, p.font_size, p.scale);
      expected.clear();
      for (const auto& g : regular)
        if (g.key.byte_offset < left) expected.push_back(g);
      for (const auto& g : styled) {
        if (g.key.byte_offset < left || g.key.byte_offset >= right) continue;
        if (g.key.glyph_id && !isolated.glyphs.empty() && g.key.glyph_id != isolated.glyphs.front().glyph_id)
          contextual = true;
        expected.push_back(g);
      }
      for (const auto& g : regular)
        if (g.key.byte_offset >= right) expected.push_back(g);
    }
  } else if (!p.rich_text_runs.empty()) return false;
  if (expected.size() != p.glyphs.size()) return false;
  float width = 0;
  selected = 0;
  for (std::size_t i = 0; i < expected.size(); ++i) {
    auto& ref = expected[i];
    ref.key.glyph_index = i;
    if (p.glyphs[i].key != ref.key || !near_x(p.glyphs[i].advance, ref.advance)) {
      std::cerr << "glyph " << i << ": expected " << ref.key.glyph_id << ", got " << p.glyphs[i].key.glyph_id << '\n';
      return false;
    }
    if (ref.key.byte_offset == left) selected += ref.advance;
    width += ref.advance;
  }
  return near_x(width, p.lines.front().size.width);
}
} // namespace

int main() {
  const auto saved = default_text_shaping_backend();
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  win.draw_frame();
  win.dispatch_keystroke({.key_code = 117}); // Preview.
  bool contextual = false;
  struct Row { Text prefix, suffix; };
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (Text marker : {"**", "*", "***"}) {
      const auto markup = std::string(beh).append(marker).append(beh).append(marker).append(beh);
      for (auto row : {Row{"", ""}, {"## ", " ###"}, {"A|B\n---|---:\n1|", ""}}) {
        const auto source = std::string(row.prefix).append(markup).append(row.suffix);
        const auto a = row.prefix.size() + left + marker.size(), b = a + beh.size();
        CHECK(e.reset(source));
        const auto& doc = e.document();
        const auto offset = doc.line_start(doc.line_at(a));
        const auto raw = doc.line(doc.line_at(a));
        for (bool reverse : {false, true}) {
          CHECK(e.select(reverse ? b : a, reverse ? a : b));
          win.draw_frame();
          PaintList list;
          std::optional<ImeTextInputPlacement> ime;
          win.window().with_context([&](const WindowRuntimeContext& cx) {
            ime = cx.platform_window.state().ime_text_input_placement;
            list.set_scale(cx.scale);
            w.paint(list, workbench_theme(cx.runtime.system_appearance()));
          });
          CHECK(w.preview_active() && doc.source() == source && !e.can_undo());
          CHECK(ime && ime->candidate_rect && ime->surrounding_text == raw);
          CHECK(ime->byte_offset == (reverse ? a : b) - offset && ime->selection_anchor == (reverse ? b : a) - offset);
          const auto* original = find_text(list, raw);
          const auto* preview = find_text(list, word);
          float width = 0;
          CHECK(original && check_glyphs(*original, {}, width, contextual));
          CHECK(preview && check_glyphs(*preview, marker, width, contextual) && width > 0);
          bool selection = false, caret = false;
          for (const auto& c : list.commands()) {
            if (c.kind == PaintCommandKind::text_selection && c.text_selection.rect.origin.x >= 640) {
              const auto& s = c.text_selection;
              selection = s.range.start == left && s.range.end == right && near_x(s.rect.size.width, width);
            }
            if (c.kind == PaintCommandKind::text_caret) {
              const auto x = c.text_caret.rect.origin.x;
              caret = c.text_caret.byte_offset == (reverse ? left : right) &&
                      near_x(x, ime->rect.origin.x) && near_x(x, ime->candidate_rect->origin.x);
            }
          }
          CHECK(selection && caret);
        }
      }
    }
  }
  set_default_text_shaping_backend(saved);
  std::cout << "markdown joining: 36 selections, distinct native medial form=" << contextual << '\n';
  return 0;
}

#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/renderer/text/text_layout.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <array>
#include <cmath>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using View = std::string_view;
constexpr RichTextAttributes bold{.font_weight = font_weight_bold};
constexpr RichTextAttributes italic{.font_style = FontStyle::italic};
constexpr RichTextAttributes both{.font_weight = font_weight_bold, .font_style = FontStyle::italic};

bool close(float a, float b) { return std::abs(a - b) < .003F; }

// Reference shapes are independent homogeneous runs, not the composed run.
struct Piece { View text; RichTextAttributes style{}; };
bool compare(View text, std::span<const RichTextRun> runs, std::initializer_list<Piece> pieces) {
  const FontDescriptor font{.family = "sans-serif", .features = {font_feature("liga", 1)}};
  for (const auto scale : {DpiScale{1}, DpiScale{1.5F}, DpiScale{2}}) {
    const auto m = measure_rich_text(text, runs, font, 17, scale);
    const auto& actual = m.shape_run;
    const auto glyphs = text_glyph_paint_metadata(actual);
    if (actual.text != text || actual.font != font || actual.byte_length != text.size()) return false;
    std::size_t base = 0, index = 0;
    float advance = 0;
    for (const auto& piece : pieces) {
      auto face = font;
      face.weight = piece.style.font_weight.value_or(font.weight);
      face.style = piece.style.font_style.value_or(font.style);
      const auto reference = shape_text(piece.text, face, 17, scale);
      if (reference.used_backend != actual.used_backend || text.substr(base, piece.text.size()) != piece.text)
        return false;
      for (auto g : text_glyph_paint_metadata(reference)) {
        g.key.byte_offset += base;
        g.key.glyph_index = index;
        if (index >= glyphs.size() || glyphs[index].key != g.key || !close(glyphs[index].advance, g.advance))
          return false;
        ++index;
      }
      base += piece.text.size();
      advance += reference.total_advance;
    }
    if (index != glyphs.size() || base != text.size() || !close(advance, m.logical_size.width) ||
        !close(m.device_size.width, advance * scale.value)) return false;
    for (const auto& g : actual.glyphs) {
      if (g.byte_offset + g.byte_length > text.size() ||
          (actual.used_backend != TextShapingBackend::deterministic_fallback &&
           g.font_fallback_face_index >= actual.font_fallback_faces.size())) return false;
    }
  }
  return true;
}
} // namespace

int main() {
  const std::array spans{RichTextSpan{0, 5, bold}, RichTextSpan{1, 4, italic},
                         RichTextSpan{2, 3, {.font_weight = font_weight_normal, .font_style = FontStyle::normal}}};
  const auto styles = build_rich_text_runs("abcde", spans);
  CHECK(styles.size() == 5 && styles[1].attributes == both && styles[3].attributes == both);
  CHECK(styles[2].attributes.font_weight == font_weight_normal &&
        styles[2].attributes.font_style == FontStyle::normal);
  constexpr RichTextRun sparse[]{{0, 1, bold}, {8, 9, bold}};
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  CHECK(compare("A plain A", sparse, {{"A plain A"}}));
  set_default_text_shaping_backend(TextShapingBackend::native);
  const auto backend = select_text_shaping_backend().used;
  if (backend == TextShapingBackend::deterministic_fallback) return 0;
  CHECK(compare("A plain A", sparse, {{"A", bold}, {" plain "}, {"A", bold}}));
  CHECK(compare("abcde", styles, {{"a", bold}, {"b", both}, {"c"}, {"d", both}, {"e", bold}}));
  constexpr RichTextRun combined[]{{0, 1, bold}, {1, 3, italic}, {4, 6, italic}};
  CHECK(compare("e\u0301海x", combined, {{"e\u0301", bold}, {"海x"}}));
  constexpr RichTextRun joined[]{{0, 1, both}, {1, 3, {.link_id = RichTextLinkId{9},
                                                      .font_weight = font_weight_bold, .font_style = FontStyle::italic}}};
  CHECK(compare("ffi!", joined, {{"ffi", both}, {"!"}}));
  // Two different visual runs, only one effective font. Neither a change
  // in link identity nor a gap in the list may poison the plain shape key.
  set_text_shape_cache_capacity(16);
  clear_text_shape_cache();
  const auto ligature = measure_rich_text("ffi", joined);
  CHECK(text_shape_cache_statistics().entry_count == 1);
  const auto hits = text_shape_cache_statistics().hit_count;
  const auto full = measure_text("ffi", FontDescriptor{.weight = font_weight_bold, .style = FontStyle::italic});
  CHECK(text_shape_cache_statistics().hit_count == hits + 1 && full.logical_size.width == ligature.logical_size.width);
  (void)measure_text("ffi");
  CHECK(text_shape_cache_statistics().entry_count == 2);
  constexpr RichTextRun emoji[]{{0, 4, italic}};
  CHECK(compare("👩🏽‍💻X", emoji, {{"👩🏽‍💻", italic}, {"X"}}));
  constexpr RichTextRun invalid[]{{1, 4, bold}, {2, 3, italic}};
  CHECK(compare("word", invalid, {{"word"}}));
  constexpr RichTextRun partial[]{{0, 3, both}};
  // Appending an unstyled suffix must not move the preceding tab stop.
  // A face's space advance can change with its weight or style.
  for (const char* family : {"sans-serif", "Segoe UI", "Times New Roman", "DejaVu Sans"}) {
    const FontDescriptor base{.family = family};
    const auto full_line = measure_rich_text("A\tB", partial, base);
    const auto mixed = measure_rich_text("A\tBx", partial, base);
    CHECK(full_line.grapheme_columns.size() == 3 && mixed.grapheme_columns.size() == 4);
    CHECK(close(full_line.grapheme_columns[1].advance, mixed.grapheme_columns[1].advance));
    const auto stop = measure_text("\t", base).logical_size.width;
    const auto first = full_line.grapheme_columns[0].advance;
    CHECK(close(first + full_line.grapheme_columns[1].advance, (std::floor(first / stop + .0001F) + 1) * stop));
  }
  const auto tab = measure_text("\t").logical_size.width;
  const auto m = measure_rich_text("ABC\tא🌊\r\nZ", partial);
  const auto& run = m.shape_run;
  CHECK(run.used_backend == backend && m.bidi_runs.size() >= 3 && m.grapheme_columns.size() == 8);
  float x = 0;
  for (auto& c : m.grapheme_columns) {
    if (c.byte_start == 3) CHECK(close(x + c.advance, (std::floor(x / tab + .0001F) + 1) * tab));
    x += c.advance;
  }
  CHECK(close(x, run.total_advance) && wrap_text_measurement(m, 1000).lines.size() == 2);
  CHECK(run.color_glyphs.size() == 1 && run.color_glyphs[0].byte_offset == 6);
  const auto& wave = run.color_glyphs[0];
  CHECK(wave.glyph_index < run.glyphs.size() && run.glyphs[wave.glyph_index].byte_offset == wave.byte_offset &&
        run.glyphs[wave.glyph_index].font_fallback_face_index == wave.font_fallback_face_index);
  std::size_t next = 0;
  for (const auto& f : run.font_runs) {
    CHECK(f.glyph_start == next && f.glyph_end <= run.glyphs.size() && f.glyph_end > next);
    CHECK(f.byte_start == run.glyphs[next].byte_offset && m.line_metrics.ascent >= f.metrics.ascent);
    for (; next < f.glyph_end; ++next) CHECK(run.glyphs[next].font_fallback_face_index == f.font_fallback_face_index);
  }
  CHECK(next == run.glyphs.size());
  std::cout << "native rich fonts: mixed faces, graphemes, ligatures, tabs, bidi, diagnostics passed\n";
  return 0;
}

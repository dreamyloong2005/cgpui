#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <cmath>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using Text = std::string_view;

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "Core Text direction " << __LINE__ << ": " #expr "\n"; return false; \
} } while (false)

bool native(const TextShapeRun& run, Text text) {
  CHECK(run.used_backend == TextShapingBackend::core_text);
  CHECK(run.fallback_reason == TextShapingFallbackReason::none);
  CHECK(run.text == text && run.byte_length == text.size());
  CHECK(!run.glyphs.empty() && run.missing_glyphs.empty());
  std::size_t previous = 0;
  for (const auto& g : run.glyphs) {
    CHECK(g.font_fallback_face_index < run.font_fallback_faces.size());
    CHECK(g.byte_offset >= previous && g.byte_offset < text.size());
    CHECK(g.byte_length > 0 && g.byte_length <= text.size() - g.byte_offset);
    const auto end = g.byte_offset + g.byte_length;
    CHECK(!is_utf8_continuation_byte(text[g.byte_offset]));
    CHECK(end == text.size() || !is_utf8_continuation_byte(text[end]));
    previous = g.byte_offset;
  }
  return true;
}

// IDs are face-local. Compare with the native glyph of the displayed
// character, while requiring the run to retain the original UTF-8 text.
bool bracket(const TextShapeRun& run, Text source, std::size_t at, const TextShapeRun& ref) {
  CHECK(native(run, source));
  CHECK(ref.glyphs.size() == 1);
  const auto& expected = ref.glyphs.front();
  const auto& face = ref.font_fallback_faces[expected.font_fallback_face_index];
  for (const auto& g : run.glyphs) {
    if (g.byte_offset != at) continue;
    CHECK(g.byte_length == 1 && g.glyph_id == expected.glyph_id);
    CHECK(run.font_fallback_faces[g.font_fallback_face_index].face_index == face.face_index);
    return true;
  }
  std::cerr << "Missing bracket at byte " << at << " in " << source << '\n';
  return false;
}

bool windows(const FontDescriptor& font, DpiScale scale) {
  const auto left = shape_text("(", font, 24, scale);
  const auto right = shape_text(")", font, 24, scale);
  CHECK(native(left, "(") && native(right, ")"));
  CHECK(left.glyphs.size() == 1 && right.glyphs.size() == 1);
  CHECK(left.glyphs.front().glyph_id != right.glyphs.front().glyph_id);
  const auto base = shape_text("(", font, 24, scale, {.direction = TextShapingDirection::right_to_left});
  CHECK(base.direction == TextShapingDirection::right_to_left && bracket(base, "(", 0, right));

  // The overrides are outside the slice, so Core Text cannot infer the
  // direction from the visible text. Exercise cold and warm cache entries.
  clear_text_shape_cache();
  for (int i = 0; i < 4; ++i) {
    const bool rtl = i % 2 == 0;
    const auto window = TextBidiWindow::resolve(rtl ? "\u202e(\u202c" : "\u202d(\u202c", 3, 4);
    CHECK(window);
    const auto& expected = rtl ? right : left;
    const auto hits = text_shape_cache_statistics().hit_count;
    const auto m = window->measure(font, 24, scale);
    if (i >= 2) CHECK(text_shape_cache_statistics().hit_count > hits);
    CHECK(m.shape_run.glyphs.size() == 1 && bracket(m.shape_run, "(", 0, expected));
    CHECK(m.bidi_runs.size() == 1 && (m.bidi_runs.front().embedding_level % 2 == 1) == rtl);
    CHECK(bracket(shape_text("(", font, 24, scale), "(", 0, left));

    // A fallback face and a surrogate pair precede the bracket. Core Text
    // reports UTF-16 indices in visual order; the public ranges stay logical.
    const auto display = TextBidiWindow::resolve_display(rtl ? "\u202e" : "\u202d", "😀(", "\u202c");
    CHECK(display);
    const auto run = display->measure(font, 24, scale).shape_run;
    CHECK(bracket(run, "😀(", 4, expected));
    const auto& emoji = run.glyphs.front();
    CHECK(emoji.byte_offset == 0 && emoji.byte_length == 4);
    CHECK(emoji.font_fallback_face_index != run.glyphs.back().font_fallback_face_index);
  }
  // The directional controls must not be swallowed by adjacent clusters.
  // Tab stops are relative to the whole line, not the last direction span.
  constexpr Text text = "x\u202e(\u202c\t";
  const auto run = shape_text(text, font, 24, scale);
  CHECK(bracket(run, text, 4, right));
  const auto zero_width = [&](std::size_t at) {
    for (const auto& g : run.glyphs)
      if (g.byte_offset == at) return g.byte_length == 3 && g.advance == 0;
    return false;
  };
  CHECK(zero_width(1) && zero_width(5));
  const auto tab = shape_text("\t", font, 24, scale);
  CHECK(native(tab, "\t") && tab.total_advance > 0);
  const auto& last = run.glyphs.back();
  CHECK(last.byte_offset == 8 && last.byte_length == 1 && last.advance > 0);
  const auto before = run.total_advance - last.advance;
  const auto stop = std::floor(before / tab.total_advance) + 1;
  CHECK(before > 0 && std::abs(run.total_advance - stop * tab.total_advance) < .01F);
  return true;
}

bool paragraphs(FontDescriptor font, DpiScale scale, bool styled) {
  auto face = font;
  if (styled) face.weight = font_weight_bold;
  const auto left = shape_text("(", face, 24, scale);
  const auto right = shape_text(")", face, 24, scale);
  CHECK(native(left, "(") && native(right, ")"));
  struct Case { Text text; std::size_t at; bool show_left; };
  constexpr Case cases[]{
      {"א(1)", 2, false}, {"א(1)", 4, true},
      {"א(בa)ג", 2, true}, {"א(בa)ג", 6, false},
  };
  for (const auto& c : cases) {
    const RichTextRun bold[]{{c.at, c.at + 1, {.font_weight = font_weight_bold}}};
    const auto m = styled ? measure_rich_text(c.text, bold, font, 24, scale)
                          : measure_text(c.text, font, 24, scale);
    CHECK(bracket(m.shape_run, c.text, c.at, c.show_left ? left : right));
  }
  if (!styled) return true;

  // Outside the bold piece, 'a' makes the paired ')' LTR. Shaping the
  // same bytes independently between Arabic numbers must still mirror it.
  constexpr Text whole = "א(a١)١", piece = "١)١";
  const RichTextRun bold[]{{4, 9, {.font_weight = font_weight_bold}}};
  for (bool first : {false, true}) {
    clear_text_shape_cache();
    for (bool standalone : {first, !first, first}) {
      if (standalone) {
        CHECK(bracket(shape_text(piece, face, 24, scale), piece, 2, left));
      } else {
        const auto m = measure_rich_text(whole, bold, font, 24, scale);
        CHECK(bracket(m.shape_run, whole, 6, right));
      }
    }
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const FontDescriptor font{.family = "Helvetica Neue"};
  for (float scale : {1.F, 1.5F, 2.F}) {
    if (!windows(font, {scale}) || !paragraphs(font, {scale}, false) ||
        !paragraphs(font, {scale}, true)) return 1;
  }
  return 0;
}

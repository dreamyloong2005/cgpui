#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/renderer/text/text_layout.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
constexpr RichTextAttributes bold{.font_weight = font_weight_bold};
constexpr RichTextAttributes italic{.font_style = FontStyle::italic};
bool near(float a, float b) { return std::abs(a - b) < .005F; }

// Each reference is shaped with the *entire* word in one face. Compare
// the glyphs owned by the selected clusters, not isolated letter shapes.
bool compare(Text text, std::span<const RichTextRun> runs, FontDescriptor base, DpiScale scale) {
  const auto m = measure_rich_text(text, runs, base, 20, scale);
  const auto& actual = m.shape_run;
  const auto plain = shape_text(text, base, 20, scale);
  CHECK(plain.used_backend == actual.used_backend && actual.text == text && actual.font == base);
  const bool native = plain.used_backend != TextShapingBackend::deterministic_fallback;
  const auto output = text_glyph_paint_metadata(actual);
  std::size_t next = 0;
  float width = 0;
  for (auto cluster = std::size_t{}; cluster < text.size();) {
    auto face = base;
    for (const auto& run : runs) {
      if (!native || cluster < run.byte_start || cluster >= run.byte_end) continue;
      face.weight = run.attributes.font_weight.value_or(base.weight);
      face.style = run.attributes.font_style.value_or(base.style);
    }
    const auto reference = shape_text(text, face, 20, scale);
    const auto glyphs = text_glyph_paint_metadata(reference);
    auto end = cluster;
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
      const auto& g = reference.glyphs[i];
      if (g.byte_offset != cluster) continue;
      end = cluster + g.byte_length;
      auto key = glyphs[i].key;
      key.glyph_index = next;
      CHECK(next < output.size());
      const auto& got = actual.glyphs[next];
      if (key != output[next].key) {
        std::cerr << text << " byte=" << cluster << " glyph=" << got.glyph_id << " expected=" << g.glyph_id << '\n';
        return false;
      }
      CHECK(near(got.advance, g.advance) && near(got.offset.x, g.offset.x) && near(got.offset.y, g.offset.y));
      width += got.advance;
      ++next;
    }
    CHECK(end > cluster);
    cluster = end;
  }
  CHECK(next == output.size() && near(width, m.logical_size.width) && near(width * scale.value, m.device_size.width));
  float columns = 0;
  for (const auto& column : m.grapheme_columns) columns += column.advance;
  CHECK(near(width, columns));
  return true;
}

bool joining() {
  constexpr RichTextRun inside[]{{2, 4, bold}};
  constexpr RichTextRun alternate[]{{0, 2, bold}, {2, 4, italic}, {6, 8, bold}};
  constexpr RichTextRun vowel[]{{2, 8, bold}};
  constexpr RichTextRun end[]{{5, 7, italic}};
  constexpr RichTextRun marked_end[]{{7, 9, bold}};
  set_default_text_shaping_backend(TextShapingBackend::native);
  for (const char* family : {"sans-serif", "Arial", "Segoe UI", "DejaVu Sans"}) {
    const FontDescriptor font{.family = family};
    for (const DpiScale scale : {DpiScale{1}, DpiScale{1.5F}, DpiScale{2}}) {
      CHECK(compare("ببب", inside, font, scale));
      CHECK(compare("ببتبب", alternate, font, scale));
      CHECK(compare("باب", inside, font, scale));
      CHECK(compare("بلا", inside, font, scale));
      CHECK(compare("بب\u064e\u0651ب", vowel, font, scale));
      CHECK(compare("ب\u200cبب", end, font, scale));
      CHECK(compare("\u200dبب", end, font, scale));
      CHECK(compare("\u200dب\u064eب", marked_end, font, scale));
      CHECK(compare("بببببببببببب", alternate, font, scale));
    }
  }
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  CHECK(compare("ببب", inside, {}, DpiScale{1}));
  return true;
}

bool cursive(Text letter, Text mark, const char* family) {
  const std::string base(letter);
  const auto word = base + base + base;
  const auto marked = base + std::string(mark);
  const auto n = base.size(), m = marked.size();
  const RichTextRun middle[]{{n, n * 2, bold}};
  const RichTextRun marked_middle[]{{m, m * 2, italic}};
  const RichTextRun tail[]{{3 + m, 3 + m + n, bold}};
  const RichTextRun broken[]{{n + 3, n * 2 + 3, italic}};
  set_default_text_shaping_backend(TextShapingBackend::native);
  const FontDescriptor face{.family = family, .weight = font_weight_bold};
  const auto reference = shape_text(word, face, 20);
  const auto single = shape_text(base, face, 20);
  if (reference.used_backend != TextShapingBackend::deterministic_fallback &&
      reference.missing_glyphs.empty() && single.missing_glyphs.empty() &&
      reference.glyph_count() == 3 && single.glyph_count() == 1) {
    std::cout << family << " bytes=" << n << " isolated=" << single.glyphs[0].glyph_id
              << " middle=" << reference.glyphs[1].glyph_id << '\n';
  }
  for (const char* name : {family, "sans-serif"}) {
    const FontDescriptor font{.family = name};
    for (const DpiScale scale : {DpiScale{1}, DpiScale{1.5F}, DpiScale{2}}) {
      CHECK(compare(word, middle, font, scale));
      CHECK(compare(marked + marked + marked, marked_middle, font, scale));
      CHECK(compare("\u200d" + marked + base, tail, font, scale));
      CHECK(compare(base + "\u200c" + base + base, broken, font, scale));
    }
  }
  return true;
}

bool marks() {
  for (auto api : {TextShapingBackend::native, TextShapingBackend::deterministic_fallback}) {
    set_default_text_shaping_backend(api);
    const auto m = measure_text("ب\u064e\u0651ت\u0650");
    CHECK(m.grapheme_columns.size() == 2 && m.grapheme_columns[0].byte_end == 6);
    CHECK(m.bidi_runs.size() == 1 && m.bidi_runs[0].direction == TextShapingDirection::right_to_left);
    constexpr RichTextRun only_marks[]{{2, 6, italic}, {8, 10, bold}};
    CHECK(compare("ب\u064e\u0651ت\u0650", {}, {}, DpiScale{1}));
    const auto styled = measure_rich_text(m.shape_run.text, only_marks);
    const auto expected = text_glyph_paint_metadata(m.shape_run);
    const auto got = text_glyph_paint_metadata(styled.shape_run);
    CHECK(expected.size() == got.size());
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(expected[i].key == got[i].key);
  }
  return true;
}

bool alternating() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  if (select_text_shaping_backend().used == TextShapingBackend::deterministic_fallback) return true;
  std::string text;
  std::vector<RichTextRun> styles;
  constexpr std::size_t count = 1024;
  for (std::size_t i = 0; i < count; ++i) {
    styles.push_back({text.size(), text.size() + 2, i % 2 ? bold : italic});
    text += "ب";
  }
  clear_text_shape_cache();
  set_text_shape_cache_capacity(32);
  const auto m = measure_rich_text(text, styles);
  CHECK(m.shape_run.used_backend == select_text_shaping_backend().used && m.grapheme_columns.size() == count);
  const auto stats = text_shape_cache_statistics();
  // Two common interior shapes plus the small set of edge windows.
  CHECK(stats.entry_count <= 10 && stats.hit_count >= count - 10);
  const auto repeat = measure_rich_text(text, styles);
  CHECK(near(repeat.logical_size.width, m.logical_size.width));
  CHECK(text_shape_cache_statistics().miss_count == stats.miss_count);
  std::cout << "alternating letters=" << count << " windows=" << stats.entry_count << " hits=" << stats.hit_count << '\n';
  return true;
}

bool cache_lifetime() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const auto backend = select_text_shaping_backend().used;
  if (backend == TextShapingBackend::deterministic_fallback) return true;
  constexpr RichTextRun runs[]{{2, 4, bold}, {6, 8, italic}};
  constexpr Text word = "ببتبب";
  // All five pieces see the whole word. With one slot, a hit in
  // the first piece is immediately evicted by the next face.
  set_text_shape_cache_capacity(0);
  clear_text_shape_cache();
  const auto reference = measure_rich_text(word, runs);
  CHECK(reference.shape_run.used_backend == backend);
  const auto cold = text_shape_cache_statistics();
  CHECK(!cold.entry_count && !cold.hit_count && cold.miss_count == 5);
  const auto glyphs = text_glyph_paint_metadata(reference.shape_run);
  for (const auto capacity : {1U, 3U}) {
    set_text_shape_cache_capacity(capacity);
    clear_text_shape_cache();
    (void)measure_rich_text(word, runs);
    const auto before = text_shape_cache_statistics();
    const auto result = measure_rich_text(word, runs);
    const auto after = text_shape_cache_statistics();
    CHECK(after.lookup_count == before.lookup_count + 5 && after.entry_count == capacity);
    CHECK(after.hit_count == before.hit_count + (capacity == 1 ? 1 : 5));
    CHECK(after.eviction_count == before.eviction_count + (capacity == 1 ? 4 : 0));
    clear_text_shape_cache();
    const auto got = text_glyph_paint_metadata(result.shape_run);
    CHECK(got.size() == glyphs.size() && near(result.logical_size.width, reference.logical_size.width));
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i].key == glyphs[i].key);
  }
  return true;
}
} // namespace

int main() {
  const bool shaped = joining();
  const bool syr = cursive("\u0712", "\u0730", "Segoe UI Historic");
  const bool nko = cursive("\u07d3", "\u07eb", "Ebrima");
  const bool man = cursive("\u0841", "\u0859", "Sans Serif Collection");
  const bool adl = cursive("\U0001e92a", "\U0001e944", "Ebrima");
  return marks() && shaped && syr && nko && man && adl && alternating() && cache_lifetime() ? 0 : 1;
}

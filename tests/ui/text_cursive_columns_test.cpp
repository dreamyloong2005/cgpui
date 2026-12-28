#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"
#include "element_flex_text_breaks_internal.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Script = TextShapingScript;
using Text = std::string_view;
struct Sample { Script script; Text base, marks; };
constexpr Sample cases[]{
    {Script::syriac, "\u0712", "\u0711\u0730\u074a"},
    {Script::syriac, "\u0860", "\u0732"},
    {Script::syriac, "\u070f\u0860", "\u0732"},
    {Script::nko, "\u07d3", "\u07eb\u07f3\u07fd"},
    {Script::mandaic, "\u0841", "\u0859\u085b"},
    {Script::adlam, "\U0001e92a", "\U0001e944\U0001e94a"},
};

bool marked(const Sample& sample) {
  const std::string letter(sample.base);
  const auto unit = std::string(letter).append(sample.marks);
  const auto text = unit + unit;
  const RichTextRun runs[]{{unit.size(), text.size(), {.font_weight = font_weight_bold}}};
  const auto m = measure_rich_text(text, runs);
  const auto& shape = m.shape_run;
  CHECK(shape.used_backend == select_text_shaping_backend().used);
  CHECK(m.grapheme_columns.size() == 2 && m.grapheme_columns[0].byte_end == unit.size());
  CHECK(m.grapheme_columns[1].byte_start == unit.size() && m.grapheme_columns[1].byte_end == text.size());
  CHECK(m.bidi_runs.size() == 1 && m.bidi_runs[0].direction == TextShapingDirection::right_to_left);
  CHECK(m.bidi_runs[0].byte_end == text.size() && m.bidi_runs[0].column_end == 2);
  CHECK(shape.script_runs.size() == 1 && shape.script_runs[0].script == sample.script);
  CHECK(shape.script_runs[0].byte_start == 0 && shape.script_runs[0].byte_end == text.size());
  for (const auto& glyph : shape.glyphs) {
    const auto end = glyph.byte_offset + glyph.byte_length;
    CHECK(end <= text.size() && end > glyph.byte_offset);
    CHECK(!detail::is_utf8_continuation(text[glyph.byte_offset]));
    CHECK(end == text.size() || !detail::is_utf8_continuation(text[end]));
  }
  const auto joined = measure_text("\u200d" + unit + letter);
  CHECK(joined.grapheme_columns.size() == 2 && joined.grapheme_columns[0].byte_end == unit.size() + 3);
  CHECK(joined.bidi_runs.size() == 1 && joined.bidi_runs[0].embedding_level == 1);
  const auto repeated = measure_text("\u200d\u200d\u200d" + unit + letter);
  CHECK(repeated.grapheme_columns.size() == 2 && repeated.bidi_runs.size() == 1);
  CHECK(repeated.bidi_runs[0].direction == TextShapingDirection::right_to_left);
  const auto mixed = measure_text("中" + text + "中");
  CHECK(mixed.grapheme_columns.size() == 4 && mixed.bidi_runs.size() == 3);
  CHECK(mixed.bidi_runs[1].column_start == 1 && mixed.bidi_runs[1].column_end == 3);
  flex_detail::ScriptBreaks breaks(mixed);
  constexpr bool want[]{false, true, false, true};
  for (const auto& c : mixed.grapheme_columns) CHECK(breaks.before(c) == want[c.column_start]);
  return true;
}

bool same_stops() {
  // A consumed ZWJ or regional indicator must not consume yet another
  // scalar. Include hard breaks on both sides of joiners and marks.
  constexpr Text atoms[]{"a", "\u200d", "\u200c", "🇧", "\u0730", "\u07fd", "\u085b",
                         "\U0001e944", "\U0001e92a", "\u0712", "\u07d3", "\u0841", "\r", "\n",
                         "\u061c", "\u200f", "\u202e", "\u2068", "\u2069", "\u070f", "\t"};
  std::size_t count = 0;
  for (auto a : atoms) for (auto b : atoms) for (auto c : atoms) for (auto d : atoms) {
    const auto text = std::string(a).append(b).append(c).append(d);
    const auto m = measure_text(text);
    std::size_t at = 0;
    for (const auto& column : m.grapheme_columns) {
      CHECK(at == column.byte_start);
      at = detail::next_grapheme_boundary(text, at);
      CHECK(at == column.byte_end);
      for (auto i = column.byte_start + 1; i < at; ++i) CHECK(!detail::can_restart_grapheme(text, i));
    }
    CHECK(at == text.size());
    ++count;
  }
  std::cout << "UI and renderer grapheme boundaries: " << count << " strings\n";
  return true;
}

// Reference predicates from before compacting the cursive mark table.
// Include the gaps: a range ending one scalar late changes editing stops.
bool mark_subset() {
  for (std::uint32_t cp = 0x0590; cp < 0x0900; ++cp) {
    const bool expected = (cp >= 0x0591 && cp <= 0x05bd) || cp == 0x05bf ||
        cp == 0x05c1 || cp == 0x05c2 || cp == 0x05c4 || cp == 0x05c5 || cp == 0x05c7 ||
        (cp >= 0x0610 && cp <= 0x061a) || (cp >= 0x064b && cp <= 0x065f) ||
        cp == 0x0670 || (cp >= 0x06d6 && cp <= 0x06dc) ||
        (cp >= 0x06df && cp <= 0x06e4) || (cp >= 0x06e7 && cp <= 0x06e8) ||
        (cp >= 0x06ea && cp <= 0x06ed) || cp == 0x0711 ||
        (cp >= 0x0730 && cp <= 0x074a) || (cp >= 0x07eb && cp <= 0x07f3) ||
        cp == 0x07fd || (cp >= 0x0859 && cp <= 0x085b) || (cp >= 0x0897 && cp <= 0x089f) ||
        (cp >= 0x08ca && cp <= 0x08e1) || (cp >= 0x08e3 && cp <= 0x08ff);
    if (cgpui::detail::is_combining_mark(cp) != expected) return false;
  }
  return true;
}

bool context_cache() {
  if (select_text_shaping_backend().used == TextShapingBackend::deterministic_fallback) return true;
  set_text_shape_cache_capacity(32);
  for (const auto& a : cases) for (const auto& b : cases) {
    clear_text_shape_cache();
    const auto word = std::string(a.base).append(b.base);
    const FontDescriptor bold{.weight = font_weight_bold};
    const RichTextRun runs[]{{a.base.size(), word.size(), {.font_weight = font_weight_bold}}};
    // Prime exactly the expected two pieces. Even without a covering
    // font, cache identity distinguishes same-script and cross-script seams.
    const bool same = a.script == b.script;
    (void)shape_text(same ? Text(word) : a.base);
    (void)shape_text(same ? Text(word) : b.base, bold);
    const auto before = text_shape_cache_statistics();
    const auto shaped = measure_rich_text(word, runs);
    const auto after = text_shape_cache_statistics();
    CHECK(shaped.grapheme_columns.size() == 2 && before.miss_count == 2);
    CHECK(after.miss_count == 2 && after.hit_count == 2);
  }
  return true;
}
} // namespace

int main() {
  if (!mark_subset()) return 12;
  for (const auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (const auto& c : cases) if (!marked(c)) return 1;
    if (backend == TextShapingBackend::deterministic_fallback && !same_stops()) return 2;
  }
  return context_cache() ? 0 : 3;
}

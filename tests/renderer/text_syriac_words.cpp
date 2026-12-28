#include "text_syriac_words.hpp"

#include "cgpui/renderer/text/text_glyphs.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace cgpui_test {
namespace {
using namespace cgpui;

// Only '+' denotes a reference-only ZWJ. Original ZWJ and ZWNJ are data.
constexpr std::string_view joiner = "\u200d";
struct Word {
  std::string_view name;
  std::string_view pattern;
};
constexpr Word words[]{
    {"beth_left", "\u0712\u0712+\u0860"},
    {"beth_right", "\u0860+\u0712\u0712"},
    {"beth_both", "\u0712\u0712+\u0860+\u0712\u0712"},
    {"lam_left", "\u0720\u0720+\u0860"},
    {"lam_inside", "\u0860+\u0720\u0720+\u0860"},
    {"lam_left_mark", "\u0720\u0732\u0720+\u0860"},
    {"lam_inside_mark", "\u0860\u0732+\u0720\u0741\u0720+\u0860"},
    {"marked", "\u0712\u0712\u0732+\u0860\u0732+\u0712\u0712"},
    {"stacked", "\u0712\u0712\u0732\u0741+\u0860\u0732\u0741+\u0712\u0712"},
    {"right_joining", "\u0712\u0712+\u0867"},
    {"real_joiner", "\u0712\u0712\u200d\u0860+\u0712\u0712"},
    {"real_blocker", "\u0712\u0712\u200c\u0860+\u0712\u0712"},
};

bool near_value(float a, float b) {
  return std::abs(a - b) <= 0.0001F;
}

// An independent RTL oracle: visit logical clusters from the end, but
// preserve the order of the glyphs (including marks) within each cluster.
bool check_visual(const TextShapeRun& run, std::string_view text, std::string_view path, bool bold) {
  if (run.used_backend != TextShapingBackend::directwrite || !run.missing_glyphs.empty() ||
      run.text != text || !run.glyph_count() || run.byte_length != text.size()) return false;
  const auto paint = text_glyph_paint_metadata(run);
  if (paint.size() != run.glyphs.size()) return false;
  float pen = 0;
  auto limit = text.size();
  for (auto end = paint.size(); end;) {
    auto first = end - 1;
    const auto at = run.glyphs[first].byte_offset;
    if (at >= limit || is_utf8_continuation_byte(text[at])) return false;
    while (first && run.glyphs[first - 1].byte_offset == at) --first;
    const auto cluster = text.substr(at, limit - at);
    for (auto i = first; i < end; ++i) {
      const auto& g = run.glyphs[i];
      const auto& p = paint[i];
      const auto& k = p.key;
      if (!g.glyph_id || g.byte_length != cluster.size() || k.glyph_index != i || k.glyph_id != g.glyph_id ||
          k.byte_offset != at || k.byte_length != g.byte_length || k.text != cluster ||
          k.font_face_path != path || k.font_face_index || k.synthetic_bold != bold || k.synthetic_oblique ||
          !near_value(p.advance, g.advance) || !near_value(p.origin.x, pen + g.offset.x) ||
          !near_value(p.origin.y, g.offset.y)) return false;
      pen += g.advance;
    }
    if (cluster == joiner || cluster == "\u200c") {
      // A zero-width joining control must stay at the cluster pen, not
      // one space past it. Comparing only with g.offset would miss this.
      if (end - first != 1 || run.glyphs[first].advance != 0 ||
          !near_value(paint[first].origin.x, pen)) return false;
    }
    limit = at;
    end = first;
  }
  return !limit && pen > 0 && near_value(pen, run.total_advance);
}

bool compare(Word word, const FontDescriptor& font, DpiScale scale, std::string_view path) {
  std::string plain, joined;
  std::vector<std::size_t> inserted;
  for (char c : word.pattern) {
    if (c == '+') {
      inserted.push_back(joined.size());
      joined += joiner;
    } else {
      plain += c;
      joined += c;
    }
  }
  const auto actual = shape_text(plain, font, 32, scale);
  const auto reference = shape_text(joined, font, 32, scale);
  if (!check_visual(actual, plain, path, font.weight == 700) ||
      !check_visual(reference, joined, path, font.weight == 700) ||
      !near_value(actual.total_advance, reference.total_advance)) return false;

  // Each extra joiner must own a distinct, zero-width cluster. No other
  // control, glyph, combining mark or original byte range can disappear.
  std::size_t i = 0, removed = 0, ligatures = 0, controls = 0;
  for (const auto& r : reference.glyphs) {
    if (removed < inserted.size() && inserted[removed] == r.byte_offset) {
      if (r.byte_length != joiner.size() || r.advance != 0) return false;
      ++removed;
      continue;
    }
    if (i >= actual.glyphs.size()) return false;
    const auto& g = actual.glyphs[i++];
    if (g.byte_offset + removed * joiner.size() != r.byte_offset || g.byte_length != r.byte_length ||
        g.glyph_id != r.glyph_id || !near_value(g.advance, r.advance) ||
        !near_value(g.offset.x, r.offset.x) || !near_value(g.offset.y, r.offset.y)) return false;
    const auto cluster = std::string_view(plain).substr(g.byte_offset, g.byte_length);
    if (cluster == joiner || cluster == "\u200c") ++controls;
    if (cluster.starts_with("\u0720") && cluster.ends_with("\u0720") &&
        cluster.size() >= 4 && g.advance > 0) ++ligatures;
  }
  return removed == inserted.size() && i == actual.glyphs.size() &&
         controls == (word.name.starts_with("real_") ? 1U : 0U) &&
         ligatures == (word.name.starts_with("lam_") ? 1U : 0U);
}
} // namespace

bool syriac_words(CursiveSample sample, cgpui::DpiScale scale, std::string_view required_path) {
  if (!syriac_boundaries(sample, scale, required_path)) return false;
  for (int weight : {400, 700}) {
    const cgpui::FontDescriptor font{.family = sample.family, .weight = static_cast<std::uint16_t>(weight)};
    for (const auto& word : words) {
      if (!compare(word, font, scale, required_path)) {
        std::cerr << "Syriac pair failed: " << word.name << " weight=" << weight << " scale=" << scale.value << '\n';
        return false;
      }
    }
    std::cout << "Syriac mixed words=" << std::size(words) << " weight=" << weight << " scale=" << scale.value << '\n';
  }
  return syriac_alaph(sample, scale, required_path);
}
} // namespace cgpui_test

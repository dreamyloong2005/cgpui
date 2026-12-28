#include "cgpui/renderer/planning/glyph_geometry.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "text_cursive_samples.hpp"
#if defined(_WIN32)
#include "text_dwrite_collection_fixture.hpp"
#include "text_syriac_controls.hpp"
#include "text_syriac_words.hpp"
#endif

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool draw(GlyphCache& cache, const std::string& text, TextGlyphPaint glyph, bool hit) {
  // Compare outlines at the same subpixel phase, not different pen positions.
  glyph.device_origin = {};
  const TextDraw command{.content = text, .byte_length = text.size(), .glyphs = {glyph}};
  const auto quads = build_textured_glyph_quads(command, cache);
  CHECK(!cache.rasterization_error() && quads.size() == 1 && quads.front().key == glyph.key);
  CHECK(!cache.lookups().empty() && cache.lookups().back().hit == hit);
  // ZWNJ must hit the older isolated entry, not the last upload.
  const auto& records = cache.upload_records();
  const auto match = std::ranges::find(records, cache.lookups().back().key, &GlyphUploadRecord::key);
  CHECK(match != records.end());
  const auto& upload = *match;
  CHECK(upload.key == cache.lookups().back().key && upload.key.glyph_id == glyph.key.glyph_id);
  CHECK(upload.key.text.empty() && upload.key.byte_offset == 0 && upload.key.byte_length == 0);
  const auto& bounds = quads.front().atlas_bounds;
  CHECK(quads.front().page_index == upload.page_index && bounds.origin.x == upload.atlas_bounds.origin.x &&
        bounds.origin.y == upload.atlas_bounds.origin.y && bounds.size.width == upload.width &&
        bounds.size.height == upload.height);
  CHECK(upload.width && upload.height && upload.stride >= upload.width);
  CHECK(upload.alpha.size() == upload.stride * upload.height);
  CHECK(std::ranges::any_of(upload.alpha, [](auto a) { return a != 0; }));
  return true;
}

bool equal_coverage(const GlyphUploadRecord& a, const GlyphUploadRecord& b) {
  return a.width == b.width && a.height == b.height && a.stride == b.stride && a.alpha == b.alpha;
}

bool probe(cgpui_test::CursiveSample sample, DpiScale scale, bool strict, std::string_view required_path = {}) {
  const auto skip = [&](const char* reason) {
    std::cout << sample.name << " scale=" << scale.value << " skipped: " << reason << '\n';
    return !strict;
  };
  const std::string letter(sample.letter);
  const auto word = letter + letter + letter;
  const auto n = letter.size();
  const FontDescriptor bold{.family = sample.family, .weight = font_weight_bold};
  const auto full = shape_text(word, bold, 32, scale);
  const auto single = shape_text(letter, bold, 32, scale);
  if (full.used_backend == TextShapingBackend::deterministic_fallback ||
      full.used_backend != single.used_backend || !full.missing_glyphs.empty() ||
      !single.missing_glyphs.empty() || full.glyph_count() != 3 || single.glyph_count() != 1)
    return skip("no native single-glyph reference");
  const auto reference = text_glyph_paint_metadata(full)[1];
  const auto alone = text_glyph_paint_metadata(single)[0];
  const auto& key = reference.key;
  if (!required_path.empty()) {
    CHECK(full.used_backend == TextShapingBackend::directwrite);
    CHECK(full.script_runs.size() == 1 && full.script_runs.front().script == TextShapingScript::syriac);
    CHECK(key.font_face_path == required_path && key.font_face_index == 0);
  }
  if (!key.glyph_id || !alone.key.glyph_id || key.glyph_id == alone.key.glyph_id ||
      key.font_face_path.empty() || key.font_face_path != alone.key.font_face_path ||
      key.font_face_index != alone.key.font_face_index || key.synthetic_bold != alone.key.synthetic_bold ||
      key.synthetic_oblique != alone.key.synthetic_oblique)
    return skip("no distinct isolated and medial forms in one face");
  CHECK(key.byte_offset == n && key.byte_length == n && key.text == letter && key.glyph_index == 1);
  const RichTextRun runs[]{{n, 2 * n, {.font_weight = font_weight_bold}}};
  const auto rich = measure_rich_text(word, runs, FontDescriptor{.family = sample.family}, 32, scale);
  CHECK(rich.shape_run.missing_glyphs.empty() && rich.shape_run.glyph_count() == 3);
  const auto middle = text_glyph_paint_metadata(rich.shape_run)[1];
  CHECK(middle.key == key);
  // Rasterize independently, then test reuse alongside the isolated form.
  GlyphCache control, mixed;
  CHECK(draw(control, word, reference, false));
  CHECK(draw(mixed, letter, alone, false));
  CHECK(draw(mixed, word, middle, false));
  CHECK(draw(mixed, word, reference, true));
#if defined(_WIN32)
  if (!required_path.empty()) {
    const auto controls = cgpui_test::syriac_joiner_controls(bold, scale, key, alone.key);
    CHECK(controls);
    for (const auto& item : *controls) CHECK(draw(mixed, item.text, item.glyph, true));
  }
#endif
  CHECK(control.upload_records().size() == 1 && mixed.upload_records().size() == 2);
  const auto& joined = mixed.upload_records()[1];
  CHECK(equal_coverage(joined, control.upload_records()[0]));
  if (equal_coverage(joined, mixed.upload_records()[0])) return skip("identical outlines");
  std::cout << sample.name << " scale=" << scale.value << " face=" << key.font_family
            << " glyph=" << alone.key.glyph_id << "->" << key.glyph_id << " alpha="
            << joined.width << 'x' << joined.height << " uploads=2 hits=" << mixed.lookups().size() - 2 << '\n';
  return true;
}
} // namespace

int main(int argc, char** argv) {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::native);
#if defined(_WIN32)
  if (argc >= 3 && std::string_view(argv[1]) == "--syriac-supplement") {
    if (argc != 3 && (argc != 4 || std::string_view(argv[3]) != "--mixed-words")) return 2;
    return cgpui_test::probe_syriac_supplement(argv[2], [argc](auto sample, auto scale, bool strict, auto path) {
      return probe(sample, scale, strict, path) && (argc == 3 || cgpui_test::syriac_words(sample, scale, path));
    }) ? 0 : 1;
  }
#endif
  if (argc != 1 && (argc != 2 || std::string_view(argv[1]) != "--require-all")) return 2;
  for (const auto& sample : cgpui_test::cursive_samples)
    for (float scale : {1.F, 1.5F, 2.F})
      if (!probe(sample, cgpui::DpiScale{scale}, argc == 2)) return 1;
  return 0;
}

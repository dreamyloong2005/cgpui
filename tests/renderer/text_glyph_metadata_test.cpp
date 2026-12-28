#include "cgpui/renderer/text/text_wrapping.hpp"

#include <array>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TextShapeRun run;
  run.font.family = "Long requested family";
  run.font_size = 14;
  run.scale = {1.5F};
  run.device_font_size = 21;
  run.used_backend = TextShapingBackend::harfbuzz;
  run.font_fallback_faces = {{.font = {.family = "Actual family"},
                              .path = "fixture/long-path-to-face.ttc", .face_index = 3,
                              .synthetic_bold = true, .synthetic_oblique = true}};
  run.font_metrics.ascent = 10;
  run.text = "海x";
  run.glyphs = {
      {.glyph_id = 25, .byte_length = 3, .advance = 8, .offset = {1, -2}},
      {.glyph_id = 26, .byte_length = 3, .offset = {-4, 1}},
      {.glyph_id = 11, .byte_offset = 3, .byte_length = 1, .font_fallback_face_index = 5, .advance = 6},
  };
  const Point origin{2, 4};
  const auto plain = text_glyph_paint_metadata(run, origin);
  CHECK(plain.size() == 3);
  const GlyphAtlasKey expected{
      .font_family = "Actual family", .font_size = 14, .scale = 1.5F, .device_font_size = 21,
      .glyph_index = 0, .glyph_id = 25, .byte_offset = 0, .byte_length = 3, .text = "海",
      .shaping_backend = TextShapingBackend::harfbuzz, .font_face_path = "fixture/long-path-to-face.ttc",
      .font_face_index = 3, .synthetic_bold = true, .synthetic_oblique = true};
  CHECK(plain[0].key == expected && plain[0].device_baseline == 15);
  CHECK(plain[0].origin.x == 3 && plain[0].origin.y == 2 && plain[0].advance == 8);
  CHECK(plain[0].device_origin.x == 4.5F && plain[0].device_origin.y == 3 && plain[0].device_advance == 12);
  CHECK(plain[1].key.text == "海" && plain[1].origin.x == 6 && plain[1].origin.y == 5);
  CHECK(plain[2].key.font_family == run.font.family && plain[2].key.font_face_path.empty());
  CHECK(plain[2].key.text == "x" && plain[2].device_baseline == 0);
  const std::array lines{
      TextWrapLine{.glyph_end = 2, .metrics = {.baseline = 12}, .origin = {4, 2}},
      TextWrapLine{.glyph_start = 2, .glyph_end = 3, .origin = {0, 20}}};
  const auto wrapped = text_glyph_paint_metadata(run, lines, origin);
  CHECK(wrapped.size() == 3 && wrapped[0].device_baseline == 18);
  for (std::size_t i = 0; i < wrapped.size(); ++i) CHECK(wrapped[i].key == plain[i].key);
  CHECK(wrapped[1].origin.x == 10 && wrapped[1].origin.y == 7);
  CHECK(wrapped[2].origin.x == 2 && wrapped[2].origin.y == 24);
  run.used_backend = TextShapingBackend::deterministic_fallback;
  const auto fallback = text_glyph_paint_metadata(run, origin);
  CHECK(fallback.size() == 3 && fallback[0].key.font_family == run.font.family);
  CHECK(fallback[0].key.font_face_path.empty() && fallback[0].device_baseline == 0);
  CHECK(fallback[0].key.text == "海" && !fallback[0].key.synthetic_bold);
  return 0;
}

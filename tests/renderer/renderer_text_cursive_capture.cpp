#include "renderer_text_cursive_capture.hpp"
#include "cgpui/ui/paint.hpp"
#include "renderer_pixel_test_support.hpp"
#include "renderer_text_cursive_pixels.hpp"
#include "text_cursive_samples.hpp"
#include "text_dwrite_collection_fixture.hpp"
#include "text_syriac_controls.hpp"

#include <iostream>
#include <iterator>
#include <vector>

namespace cgpui_test {
namespace {
using namespace cgpui;
constexpr unsigned side = cursive_tile_side;
constexpr Color white{1, 1, 1, 1};

// Keep the same pen and baseline relative to each tile. Only the selected
// outline should differ, not the advance of the preceding regular letter.
TextDraw tile(const std::string& text, TextGlyphPaint glyph, unsigned col, unsigned row, DpiScale scale) {
  const float x = static_cast<float>(col * side), y = static_cast<float>(row * side);
  glyph.device_origin = {x + 16, y + 60 - glyph.device_baseline};
  glyph.origin = {glyph.device_origin.x / scale.value, glyph.device_origin.y / scale.value};
  const Rect bounds{{x / scale.value, y / scale.value}, {side / scale.value, side / scale.value}};
  return {.bounds = bounds, .color = white, .content = text, .byte_length = text.size(),
          .font_size = 32, .scale = scale, .device_font_size = 32 * scale.value, .glyphs = {glyph}};
}

bool append_row(std::vector<TextDraw>& draws, CursiveSample sample, unsigned row, DpiScale scale,
                std::string_view required_path = {}) {
  const std::string letter(sample.letter);
  const auto word = letter + letter + letter;
  const FontDescriptor bold{.family = sample.family, .weight = font_weight_bold};
  const auto full = shape_text(word, bold, 32, scale);
  const auto isolated = shape_text(letter, bold, 32, scale);
  if (full.used_backend != TextShapingBackend::directwrite ||
      isolated.used_backend != full.used_backend) return false;
  if (!full.missing_glyphs.empty() || !isolated.missing_glyphs.empty() ||
      full.glyph_count() != 3 || isolated.glyph_count() != 1 ||
      !full.glyphs[1].glyph_id || !isolated.glyphs[0].glyph_id ||
      full.glyphs[1].glyph_id == isolated.glyphs[0].glyph_id) {
    std::cout << sample.name << ": no distinct native control on this host\n";
    return required_path.empty();
  }
  const auto single = text_glyph_paint_metadata(isolated)[0];
  const auto control = text_glyph_paint_metadata(full)[1];
  if (control.key.font_face_path.empty() || control.key.font_face_path != single.key.font_face_path ||
      control.key.font_face_index != single.key.font_face_index ||
      control.key.synthetic_bold != single.key.synthetic_bold ||
      control.key.synthetic_oblique != single.key.synthetic_oblique) return false;
  const RichTextRun runs[]{{letter.size(), 2 * letter.size(), {.font_weight = font_weight_bold}}};
  PaintList list;
  list.set_scale(scale);
  list.fill_rich_text({{}, {512, 96}}, white, word, runs, {}, {.family = sample.family}, 32);
  if (list.commands().size() != 1) return false;
  const auto& rich = list.commands().front().text;
  if (rich.glyphs.size() != 3 || rich.glyphs[1].key != control.key) return false;
  draws.push_back(tile(letter, single, 0, row, scale));
  draws.push_back(tile(word, control, 1, row, scale));
  draws.push_back(tile(word, rich.glyphs[1], 2, row, scale));
  if (required_path.empty()) return true;
  if (control.key.font_face_path != required_path || control.key.font_face_index != 0) return false;
  const auto controls = syriac_joiner_controls(bold, scale, control.key, single.key);
  if (!controls) return false;
  unsigned col = 3;
  for (const auto& item : *controls) draws.push_back(tile(item.text, item.glyph, col++, row, scale));
  return true;
}
} // namespace

bool text_cursive_capture(RendererPixelTestWindow& window) {
  constexpr auto rows = std::size(cursive_samples);
  (void)window.resize_client(3 * side, rows * side);
  for (float factor : {1.F, 1.5F, 2.F}) {
    const DpiScale scale{factor};
    std::vector<TextDraw> draws;
    std::vector<unsigned> active;
    for (unsigned i = 0; i < rows; ++i) {
      const auto before = draws.size();
      if (!append_row(draws, cursive_samples[i], i, scale)) return false;
      if (draws.size() != before) active.push_back(i);
    }
    if (active.empty()) return false;
    const auto pixels = capture_pixels_at_scale(window, scale, {.a = 1}, [&](RenderFrame& frame) {
      for (const auto& draw : draws) frame.draw_text(draw);
    });
    if (!pixels || pixels->width != 3 * side || pixels->height != rows * side) return false;
    for (auto row : active)
      if (!verify_cursive_pixels(*pixels, row, cursive_samples[row].name, factor, false)) return false;
  }
  return true;
}

bool text_syriac_capture(RendererPixelTestWindow& window, const char* path) {
  (void)window.resize_client(5 * side, side);
  return probe_syriac_supplement(path, [&](CursiveSample sample, DpiScale scale, bool strict,
                                            std::string_view face) {
    std::vector<TextDraw> draws;
    if (!strict || face.empty() || !append_row(draws, sample, 0, scale, face) || draws.size() != 5)
      return false;
    const auto pixels = capture_pixels_at_scale(window, scale, {.a = 1}, [&](RenderFrame& frame) {
      for (const auto& draw : draws) frame.draw_text(draw);
    });
    return pixels && pixels->height == side &&
           verify_cursive_pixels(*pixels, 0, sample.name, scale.value, true);
  });
}
} // namespace cgpui_test

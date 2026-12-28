#include "renderer_text_brackets_capture.hpp"
#include "cgpui/ui/paint.hpp"
#include "renderer_pixel_test_support.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <string_view>

namespace cgpui_test {
namespace {
using namespace cgpui;
constexpr unsigned width = 384, pitch = 128;
constexpr Rect bounds{{8, 8}, {176, 48}};
constexpr Color white{1, 1, 1, 1};
constexpr std::string_view sample = "\u05d0(12)";

// Fixed visual order: logical 4,2,3,1,0. Shape each displayed character
// independently, including the bold opening source bracket (visual slot 3).
// No reference outline, advance or baseline comes from the tested line.
TextDraw control(DpiScale scale, bool bold, bool mirror) {
  TextDraw draw{.bounds = bounds, .color = white, .font = {.family = "Segoe UI"},
                .font_size = 32, .scale = scale, .device_font_size = 32 * scale.value};
  const float dy = mirror ? pitch : 2 * pitch;
  draw.bounds.origin.y += dy / scale.value;
  const std::string_view cells[]{mirror ? "(" : ")", "1", "2", mirror ? ")" : "(", "\u05d0"};
  float x = bounds.origin.x, baseline = 0;
  for (auto cell : cells) {
    auto font = draw.font;
    if (bold && draw.glyphs.size() == 3) font.weight = font_weight_bold;
    const auto shape = shape_text(cell, font, 32, scale, {.direction = TextShapingDirection::left_to_right});
    if (shape.used_backend != TextShapingBackend::directwrite || shape.glyphs.size() != 1 ||
        !shape.glyphs[0].glyph_id || !shape.missing_glyphs.empty()) return {};
    auto glyphs = text_glyph_paint_metadata(shape, Point{x, bounds.origin.y});
    if (glyphs.size() != 1) return {};
    auto& g = glyphs.front();
    if (g.device_baseline > baseline) baseline = g.device_baseline;
    g.origin.y += dy / scale.value;
    g.device_origin.y += dy;
    g.key.glyph_index = draw.glyphs.size();
    g.key.byte_offset = draw.content.size();
    draw.content += cell;
    draw.glyphs.push_back(g);
    x += g.advance;
  }
  for (auto& g : draw.glyphs) g.device_baseline = baseline;
  draw.byte_length = draw.content.size();
  return draw;
}

bool verify(const RendererFramePixels& pixels, const TextDraw& reference, bool bold) {
  if (pixels.width != width || pixels.height != 3 * pitch) return false;
  unsigned mismatch = 0;
  std::array<unsigned, width> ink{}, diff{};
  for (unsigned y = 0; y < pitch; ++y) {
    for (unsigned x = 0; x < width; ++x) {
      const auto actual = pixels.pixel_rgba8(x, y);
      const auto expected = pixels.pixel_rgba8(x, y + pitch);
      const auto wrong = pixels.pixel_rgba8(x, y + 2 * pitch);
      if (!actual || !expected || !wrong) return false;
      if (*actual != *expected) ++mismatch;
      if ((*expected)[0] > 32) ++ink[x];
      if (((*expected)[0] > 32) != ((*wrong)[0] > 32)) ++diff[x];
    }
  }
  unsigned contrast[5]{};
  for (unsigned i = 0; i < 5; ++i) {
    const auto& g = reference.glyphs[i];
    const float left = g.device_origin.x, right = left + g.device_advance;
    if (!(0 <= left && left < right && right <= width)) return false;
    unsigned columns = 0;
    const auto end = static_cast<unsigned>(std::ceil(right));
    for (auto x = static_cast<unsigned>(std::ceil(left)); x < end; ++x) {
      if (ink[x]) ++columns;
      contrast[i] += diff[x];
    }
    if (columns < 3) return false;
  }
  std::cout << "bidi brackets scale=" << reference.scale.value << " bold=" << bold
            << " mismatch=" << mismatch << " left_diff=" << contrast[0]
            << " right_diff=" << contrast[3] << '\n';
  return !mismatch && contrast[0] >= 20 && contrast[3] >= 20;
}
} // namespace

bool text_brackets_capture(RendererPixelTestWindow& window) {
  (void)window.resize_client(width, 3 * pitch);
  const FontDescriptor font{.family = "Segoe UI"};
  const RichTextRun runs[]{{2, 3, {.font_weight = font_weight_bold}}};
  for (float factor : {1.F, 1.5F, 2.F}) for (bool bold : {false, true}) {
    const DpiScale scale{factor};
    PaintList list;
    list.set_scale(scale);
    if (bold) list.fill_rich_text(bounds, white, sample, runs, {}, font, 32);
    else list.fill_text(bounds, white, sample, font, 32);
    if (list.commands().size() != 1) return false;
    const auto& p = list.commands().front().text;
    if (p.content != sample || p.lines.size() != 1 || p.glyphs.size() != 5) return false;
    const TextDraw actual{.bounds = p.bounds, .color = p.color, .font = p.font, .content = p.content,
                          .byte_length = p.byte_length, .font_size = p.font_size, .scale = p.scale,
                          .device_font_size = p.device_font_size, .glyphs = p.glyphs,
                          .lines = p.lines, .rich_text_runs = p.rich_text_runs};
    const auto reference = control(scale, bold, true);
    const auto wrong = control(scale, bold, false);
    if (reference.glyphs.size() != 5 || wrong.glyphs.size() != 5) return false;
    const auto pixels = capture_pixels_at_scale(window, scale, {.a = 1}, [&](RenderFrame& frame) {
      frame.draw_text(actual);
      frame.draw_text(reference);
      frame.draw_text(wrong);
    });
    if (!pixels || !verify(*pixels, reference, bold)) return false;
    if (p.glyphs[1].key.byte_offset != 2 || p.glyphs[1].key.text != "(" ||
        p.glyphs[4].key.byte_offset != 5 || p.glyphs[4].key.text != ")") return false;
  }
  return true;
}
} // namespace cgpui_test

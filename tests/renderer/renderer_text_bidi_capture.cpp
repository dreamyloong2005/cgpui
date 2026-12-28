#include "renderer_text_bidi_capture.hpp"
#include "cgpui/ui/paint.hpp"
#include "renderer_pixel_test_support.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <string_view>

namespace cgpui_test {
namespace {
using namespace cgpui;
constexpr unsigned width = 512, pitch = 128;
constexpr Rect bounds{{8, 8}, {240, 48}};
constexpr Color white{1, 1, 1, 1};
constexpr std::string_view sample = "A\u05d0\u05d1" "12" "\u05d2\u05d3Z";
using Order = std::array<unsigned, 8>;
// Left to right: A, dalet, gimel, 1, 2, bet, alef, Z. The number is
// embedded in the Hebrew run, not a separator between two reversed words.
constexpr Order visual{0, 6, 5, 3, 4, 2, 1, 7};
constexpr Order logical{0, 1, 2, 3, 4, 5, 6, 7};
constexpr Order reversed_digits{0, 6, 5, 4, 3, 2, 1, 7};

// Use DirectWrite for outlines, offsets and advances only. Overwrite every
// pen position from the prescribed order, never from the tested layout.
TextDraw control(const TextShapeRun& shape, Order order, unsigned row) {
  TextDraw draw{.bounds = bounds, .color = white, .font = shape.font,
                .content = shape.text, .byte_length = shape.byte_length,
                .font_size = shape.font_size, .scale = shape.scale,
                .device_font_size = shape.device_font_size,
                .glyphs = text_glyph_paint_metadata(shape)};
  if (draw.glyphs.size() != order.size()) return {};
  const float dy = static_cast<float>(row * pitch);
  draw.bounds.origin.y += dy / shape.scale.value;
  float x = bounds.origin.x;
  for (auto index : order) {
    const auto& g = shape.glyphs[index];
    auto& out = draw.glyphs[index];
    out.origin = {x + g.offset.x, draw.bounds.origin.y + g.offset.y};
    out.device_origin = {out.origin.x * shape.scale.value,
                         (bounds.origin.y + g.offset.y) * shape.scale.value + dy};
    x += g.advance;
  }
  return draw;
}

bool verify(const RendererFramePixels& pixels, const TextDraw& expected, float scale) {
  if (pixels.width != width || pixels.height != 4 * pitch) return false;
  std::array<bool, width> ink{};
  unsigned mismatch = 0, logical_diff = 0, digit_diff = 0;
  for (unsigned y = 0; y < pitch; ++y) {
    for (unsigned x = 0; x < width; ++x) {
      const auto actual = pixels.pixel_rgba8(x, y);
      const auto reference = pixels.pixel_rgba8(x, y + pitch);
      const auto source = pixels.pixel_rgba8(x, y + 2 * pitch);
      const auto flipped = pixels.pixel_rgba8(x, y + 3 * pitch);
      if (!actual || !reference || !source || !flipped) return false;
      if ((*actual)[0] > 32) ink[x] = true;
      if (*actual != *reference) ++mismatch;
      if (((*reference)[0] > 32) != ((*source)[0] > 32)) ++logical_diff;
      if (((*reference)[0] > 32) != ((*flipped)[0] > 32)) ++digit_diff;
    }
  }
  std::cout << "bidi Hebrew+12 scale=" << scale << " mismatch=" << mismatch
            << " logical_diff=" << logical_diff << " digit_diff=" << digit_diff << '\n';
  if (mismatch || logical_diff < 20 || digit_diff < 20) return false;
  // Equal empty or clipped rows are not evidence of correct placement.
  for (const auto& g : expected.glyphs) {
    const float left = g.device_origin.x, right = left + g.device_advance;
    if (!(0 <= left && left < right && right <= width)) return false;
    unsigned columns = 0;
    const auto end = static_cast<unsigned>(std::ceil(right));
    for (auto x = static_cast<unsigned>(std::ceil(left)); x < end; ++x)
      if (ink[x]) ++columns;
    if (columns < 3) return false;
  }
  return true;
}
} // namespace

bool text_bidi_capture(RendererPixelTestWindow& window) {
  (void)window.resize_client(width, 4 * pitch);
  const FontDescriptor font{.family = "Segoe UI"};
  for (float factor : {1.F, 1.5F, 2.F}) {
    const DpiScale scale{factor};
    const auto shape = shape_text(sample, font, 32, scale);
    if (shape.used_backend != TextShapingBackend::directwrite || !shape.missing_glyphs.empty() ||
        shape.glyphs.size() != visual.size()) return false;
    PaintList list;
    list.set_scale(scale);
    list.fill_text(bounds, white, sample, font, 32);
    if (list.commands().size() != 1) return false;
    const auto& p = list.commands().front().text;
    if (p.lines.size() != 1 || p.glyphs.size() != visual.size()) return false;
    const TextDraw actual{.bounds = p.bounds, .color = p.color, .font = p.font, .content = p.content,
                          .byte_length = p.byte_length, .font_size = p.font_size, .scale = p.scale,
                          .device_font_size = p.device_font_size, .glyphs = p.glyphs, .lines = p.lines};
    const auto expected = control(shape, visual, 1);
    const auto source = control(shape, logical, 2);
    const auto flipped = control(shape, reversed_digits, 3);
    if (expected.glyphs.empty() || source.glyphs.empty() || flipped.glyphs.empty()) return false;
    const auto pixels = capture_pixels_at_scale(window, scale, {.a = 1}, [&](RenderFrame& frame) {
      frame.draw_text(actual);
      frame.draw_text(expected);
      frame.draw_text(source);
      frame.draw_text(flipped);
    });
    if (!pixels || !verify(*pixels, expected, factor)) return false;
    // Bidi changes origins, not the source-order glyph vector or atlas keys.
    constexpr Order offsets{0, 1, 3, 5, 6, 7, 9, 11};
    for (unsigned i = 0; i < offsets.size(); ++i) {
      const auto& g = p.glyphs[i];
      const auto& ref = expected.glyphs[i];
      if (g.key.glyph_index != i || g.key.byte_offset != offsets[i] || !g.key.glyph_id ||
          g.key != ref.key || std::abs(g.origin.x - ref.origin.x) > .01F) return false;
    }
  }
  return true;
}
} // namespace cgpui_test

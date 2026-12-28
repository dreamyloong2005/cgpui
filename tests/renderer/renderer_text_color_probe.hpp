#pragma once

#include "cgpui/renderer/renderer_commands.hpp"
#include "cgpui/renderer/renderer_frame_pixels.hpp"
#include "cgpui/renderer/text/text_glyphs.hpp"

namespace cgpui_test {

// Two copies of one atlas glyph, with a clear gap in the lower half of a
// 64x64 frame. Only the second cluster overrides the draw's red foreground.
inline cgpui::TextDraw text_color_probe(const cgpui::FontDescriptor& font) {
  const auto shaped = cgpui::shape_text("AA", font, 20.0F);
  cgpui::TextDraw draw{
      .bounds = {.origin = {4.0F, 32.0F}, .size = {60.0F, 32.0F}},
      .color = {.r = 1.0F},
      .font = font,
      .content = shaped.text,
      .byte_length = shaped.byte_length,
      .font_size = 20.0F,
      .device_font_size = 20.0F,
      .glyphs = cgpui::text_glyph_paint_metadata(shaped, {4.0F, 32.0F}),
      .rich_text_runs = {{.byte_start = 1, .byte_end = 2,
                          .attributes = {.foreground = cgpui::Color{.g = 1.0F}}}}};
  // Match the first pen's subpixel bucket regardless of kerning or font.
  for (auto& glyph : draw.glyphs) {
    const float x = glyph.key.byte_offset == 0 ? 4.0F : 44.0F;
    glyph.origin.x = glyph.device_origin.x = x;
  }
  return draw;
}

inline bool text_color_probe_matches(const cgpui::RendererFramePixels& pixels) {
  if (!pixels.valid()) return false;
  std::size_t red = 0, green = 0;
  for (std::uint32_t y = 32; y < pixels.height; ++y) {
    for (std::uint32_t x = 0; x < pixels.width; ++x) {
      const auto pixel = pixels.pixel_rgba8(x, y);
      if (!pixel || (*pixel)[2] > 3) return false;
      if (x >= 24 && (*pixel)[0] > 3) return false;
      if (x < 40 && (*pixel)[1] > 3) return false;
      if ((*pixel)[0] > 32) ++red;
      if ((*pixel)[1] > 32) ++green;
    }
  }
  return red >= 12 && green >= 12;
}

} // namespace cgpui_test

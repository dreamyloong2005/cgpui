#include "renderer_text_pixel_shape_support.hpp"
#include "cgpui/renderer/renderer_commands.hpp"
#include "cgpui/renderer/text/text_glyphs.hpp"

#include <algorithm>

namespace cgpui_test {
cgpui::TextDraw text_shape_probe(std::string_view content, const char* family) {
  const cgpui::FontDescriptor font{.family = family};
  return cgpui::TextDraw{
      .bounds = {.origin = {8.0F, 8.0F}, .size = {48.0F, 24.0F}},
      .color = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 1.0F},
      .font = font,
      .content = std::string(content),
      .byte_length = content.size(),
      .font_size = 20.0F, .device_font_size = 20.0F,
      .glyphs = cgpui::text_glyph_paint_metadata(cgpui::shape_text(content, font, 20.0F), {8.0F, 8.0F}),
  };
}

bool TextInkShape::shaped() const {
  return right > left && bottom > top && pixels >= 20 &&
      pixels < static_cast<std::size_t>(right - left) * (bottom - top) * 85 / 100;
}

TextInkShape text_ink_shape(const cgpui::RendererFramePixels& pixels) {
  TextInkShape ink{.left = pixels.width, .top = pixels.height};
  for (std::uint32_t y = 0; y < pixels.height; ++y) {
    for (std::uint32_t x = 0; x < pixels.width; ++x) {
      const auto color = pixels.pixel_rgba8(x, y);
      if (color && (*color)[0] > 16 && (*color)[1] > 16 && (*color)[2] > 16) {
        ++ink.pixels;
        ink.left = (std::min)(ink.left, x); ink.top = (std::min)(ink.top, y);
        ink.right = (std::max)(ink.right, x + 1); ink.bottom = (std::max)(ink.bottom, y + 1);
      }
    }
  }
  return ink;
}

} // namespace cgpui_test

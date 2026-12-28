#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"

#include <string_view>

namespace cgpui { struct TextDraw; }
namespace cgpui_test {
struct TextInkShape {
  std::size_t pixels = 0;
  std::uint32_t left = 0, top = 0, right = 0, bottom = 0;
  [[nodiscard]] bool shaped() const;
};
[[nodiscard]] TextInkShape text_ink_shape(const cgpui::RendererFramePixels& pixels);
[[nodiscard]] cgpui::TextDraw text_shape_probe(std::string_view content, const char* family);
} // namespace cgpui_test

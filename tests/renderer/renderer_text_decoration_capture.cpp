#include "renderer_text_decoration_capture.hpp"
#include "renderer_pixel_test_support.hpp"

#include <iostream>

namespace cgpui_test {
bool text_decoration_capture(RendererPixelTestWindow& window) {
  // The order matters: a clipped highlight covers the red paper, a blue
  // caret covers the highlight, and a final solid covers part of the caret.
  const auto marks = capture_pixels_at_scale(window, {2}, {.a = 1.0F},
      [](cgpui::RenderFrame& frame) {
        frame.draw_rect({.rect = {{1, 1}, {24, 24}}, .color = {1, 0, 0, 1}});
        frame.draw_text_selection({.rect = {{2, 2}, {21, 21}}, .color = {0, 1, 0, 1},
                                   .clip_rect = cgpui::Rect{{5, 5}, {12, 12}}});
        frame.draw_text_caret({.rect = {{9, 6}, {2, 10}}, .color = {0, 0, 1, 1}});
        frame.draw_rect({.rect = {{7, 13}, {6, 4}}, .color = {1, 1, 1, 1}});
      });
  if (!marks || !pixel_near(*marks, 7, 14, {255, 0, 0, 255}) ||
      !pixel_near(*marks, 13, 14, {0, 255, 0, 255}) ||
      !pixel_near(*marks, 20, 14, {0, 0, 255, 255}) ||
      !pixel_near(*marks, 20, 29, {255, 255, 255, 255})) {
    std::cerr << "Expected clipped selection and caret in authored order at 2x.\n";
    return false;
  }
  return true;
}
} // namespace cgpui_test

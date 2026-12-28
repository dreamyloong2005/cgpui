#include "renderer_pixel_test_support.hpp"
#include "renderer_text_bidi_capture.hpp"
#include "renderer_text_brackets_capture.hpp"
#include "renderer_text_color_probe.hpp"
#include "renderer_text_cursive_capture.hpp"
#include "renderer_text_decoration_capture.hpp"
#include "renderer_text_pixel_shape_support.hpp"

#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
  const bool supplement = argc == 3 && std::string_view(argv[1]) == "--syriac-supplement";
  if (argc != 1 && !supplement) return 10;
  cgpui_test::RendererPixelTestWindow window(L"CGPUIRendererTextPixelTestWindow", L"CGPUI Renderer Text Pixel Test");
  if (!window.valid()) return 11;
  if (supplement) return cgpui_test::text_syriac_capture(window, argv[2]) ? 0 : 12;
  std::vector<std::vector<std::uint8_t>> masks;
  for (const auto* content : {"A", "B", "\xE4\xB8\xAD", "\xE6\x96\x87", " "}) {
    auto pixels = cgpui_test::capture_pixels(window, {.a = 1.0F},
        [&](cgpui::RenderFrame& frame) { frame.draw_text(cgpui_test::text_shape_probe(content, "Segoe UI")); });
    if (!pixels || !pixels->valid() ||
        !cgpui_test::pixel_near(*pixels, 1, 1, {0, 0, 0, 255})) return 1;
    const auto ink = cgpui_test::text_ink_shape(*pixels);
    if (std::string_view(content) == " ") {
      if (ink.pixels != 0) return 2;
    } else if (!ink.shaped() || ink.bottom > pixels->height / 2) {
      std::cerr << "Glyph has no recognizable silhouette: ink=" << ink.pixels << '\n';
      return 3;
    }
    masks.push_back(std::move(pixels->rgba8));
  }
  if (masks[0] == masks[1] || masks[2] == masks[3]) return 4;
  const auto colors = cgpui_test::capture_pixels(window, {.a = 1.0F},
      [](cgpui::RenderFrame& frame) {
        frame.draw_text(cgpui_test::text_color_probe({.family = "Segoe UI"}));
      });
  if (!colors || !cgpui_test::text_color_probe_matches(*colors)) {
    std::cerr << "Expected separate red and green glyphs with a clear gap.\n";
    return 5;
  }
  if (!cgpui_test::text_decoration_capture(window)) return 6;
  if (!cgpui_test::text_cursive_capture(window)) return 7;
  if (!cgpui_test::text_bidi_capture(window)) return 8;
  if (!cgpui_test::text_brackets_capture(window)) return 9;
  std::cout << "Selected renderer pixel capture passed: Latin/CJK, whitespace, colors, selection, caret, cursive and bidi.\n";
  return 0;
}

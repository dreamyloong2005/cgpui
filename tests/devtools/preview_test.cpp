#include "cgpui/devtools/preview.hpp"

#include <limits>

int main() {
  using namespace cgpui;
  using namespace cgpui::devtools;
  RendererFramePixels pixels{.width = 4, .height = 2, .rgba8 = std::vector<std::uint8_t>(32, 128)};
  // Deliberately different logical and pixel aspect ratios.
  const auto p = fit_preview({{10, 20}, {200, 200}}, {100, 60}, pixels);
  if (p.image.origin.x != 10 || p.image.origin.y != 70 ||
      p.image.size.width != 200 || p.image.size.height != 100) return 1;
  if (p.logical_point({110, 69}) || p.logical_point({210, 120}) ||
      p.logical_point({10, 170}) || p.logical_point({9, 120})) return 2;
  const auto at = p.logical_point({60, 120});
  if (!at || at->x != 25 || at->y != 30) return 3;
  auto outline = p.outline({{-10, 30}, {35, 50}});
  if (!outline || outline->origin.x != 10 || outline->origin.y != 120 ||
      outline->size.width != 50 || outline->size.height != 50 ||
      p.outline({{110, 0}, {20, 20}})) return 4;
  const auto wide = fit_preview({{}, {300, 100}}, {2, 1}, pixels);
  if (wide.logical_point({49, 0}) || !wide.logical_point({50, 0})) return 5;
  const auto linear = preview_image({1}, p.viewport, pixels);
  if (!linear || linear->bitmap.pixels != pixels.rgba8 || linear->bitmap.stride != 16) return 6;
  pixels.encoding = RendererFramePixelEncoding::srgb;
  pixels.rgba8[0] = 255;
  const auto image = preview_image({1}, p.viewport, pixels);
  if (!image || image->bitmap.pixels[0] != 255 || image->bitmap.pixels[1] != 55 ||
      image->bitmap.pixels[3] != 128 || pixels.rgba8[1] != 128) return 7;
  if (preview_image({}, p.viewport, pixels) ||
      fit_preview({{}, {32, 64}}, {std::numeric_limits<float>::infinity(), 1}, pixels)
          .logical_point({1, 1})) return 8;
  pixels.rgba8.pop_back();
  return preview_image({1}, p.viewport, pixels) ||
      fit_preview({{}, {20, 10}}, p.viewport, pixels).logical_point({1, 1}) ? 9 : 0;
}

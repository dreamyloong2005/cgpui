#include "cgpui/devtools/preview.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace cgpui::devtools {
namespace {
bool positive(Size size) {
  return size.width > 0 && size.height > 0 &&
         std::isfinite(size.width) && std::isfinite(size.height);
}

std::array<std::uint8_t, 256> linear_table() {
  std::array<std::uint8_t, 256> table{};
  for (std::size_t i = 0; i < table.size(); ++i) {
    const double s = i / 255.;
    const double value = s <= .04045 ? s / 12.92 : std::pow((s + .055) / 1.055, 2.4);
    table[i] = static_cast<std::uint8_t>(std::lround(value * 255));
  }
  return table;
}
} // namespace

Preview fit_preview(Rect area, Size viewport, const RendererFramePixels& pixels) {
  if (!positive(area.size) || !positive(viewport) || !pixels.valid() ||
      !std::isfinite(area.origin.x) || !std::isfinite(area.origin.y)) return {};
  const float scale = std::min(area.size.width / pixels.width, area.size.height / pixels.height);
  const Size size{pixels.width * scale, pixels.height * scale};
  return {{{area.origin.x + (area.size.width - size.width) / 2,
            area.origin.y + (area.size.height - size.height) / 2}, size}, viewport};
}

std::optional<Point> Preview::logical_point(Point point) const {
  if (!positive(image.size) || !positive(viewport) || !contains(image, point)) return {};
  return Point{(point.x - image.origin.x) / image.size.width * viewport.width,
               (point.y - image.origin.y) / image.size.height * viewport.height};
}

std::optional<Rect> Preview::outline(Rect bounds) const {
  if (!positive(image.size) || !positive(viewport) || !positive(bounds.size) ||
      !std::isfinite(bounds.origin.x) || !std::isfinite(bounds.origin.y)) return {};
  const float x = std::max(0.f, bounds.origin.x);
  const float y = std::max(0.f, bounds.origin.y);
  const float right = std::min(viewport.width, bounds.origin.x + bounds.size.width);
  const float bottom = std::min(viewport.height, bounds.origin.y + bounds.size.height);
  if (right <= x || bottom <= y) return {};
  const float sx = image.size.width / viewport.width;
  const float sy = image.size.height / viewport.height;
  return Rect{{image.origin.x + x * sx, image.origin.y + y * sy},
              {(right - x) * sx, (bottom - y) * sy}};
}

std::optional<ImageAsset> preview_image(
    ImageAssetId id, Size viewport, const RendererFramePixels& pixels) {
  if (!id.value || !positive(viewport) || !pixels.valid() ||
      pixels.row_byte_count() > std::numeric_limits<std::uint32_t>::max()) return {};
  ImageAsset image{.id = id, .logical_size = viewport,
      .bitmap = {.width = pixels.width, .height = pixels.height,
                 .stride = static_cast<std::uint32_t>(pixels.row_byte_count()),
                 .pixels = pixels.rgba8}};
  if (pixels.encoding == RendererFramePixelEncoding::srgb) {
    static const auto linear = linear_table();
    auto& data = image.bitmap.pixels;
    for (std::size_t i = 0; i < data.size(); i += 4) {
      for (std::size_t j = i; j < i + 3; ++j) data[j] = linear[data[j]];
    }
  }
  return image;
}

} // namespace cgpui::devtools

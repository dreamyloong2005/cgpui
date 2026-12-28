#include "reader_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::pdf::detail {
namespace {
constexpr unsigned thumbnail_edge = 256;
constexpr std::size_t thumbnail_bytes = thumbnail_edge * thumbnail_edge * 4;
constexpr std::size_t reduced_bytes = page_bytes - 2 * thumbnail_bytes;
static_assert(3 * reduced_bytes + max_thumbnails * thumbnail_bytes <= 3 * page_bytes);
} // namespace

Raster thumbnail_raster(int rotation) {
  return {thumbnail_edge, thumbnail_edge, 0, 100, rotation, true};
}

resources::Key Raster::key(std::uint32_t page) const {
  // 17 bits page, two 14-bit physical edges, 11-bit DPI, 5-bit zoom,
  // 2-bit turn, then a role bit (never alias a body page, even at 256px).
  using K = resources::Key;
  return page | (K(width) << 17) | (K(height) << 31) | (K(dpi) << 45) |
         (K(zoom / 25) << 56) | (K(rotation / 90) << 61) | (preview ? thumbnail_bit : 0);
}

std::size_t Raster::reservation() const {
  if (preview) return thumbnail_bytes;
  // Only sub-100% zoom can expose three body slots simultaneously.
  // Keep this a function of the key, never of sidebar visibility.
  return zoom < 100 ? reduced_bytes : page_bytes;
}

resources::ImageResult Raster::draw(PdfDocumentProvider& doc, resources::Key key,
                            std::stop_token stop) const {
  const auto page = static_cast<std::uint32_t>(key & 0x1ffff);
  auto size = doc.page_size(page, stop);
  if (!size) return std::unexpected(message(size.error()));
  auto [w, h] = *size;
  if (!(w > 0 && h > 0 && w <= 200'000 && h <= 200'000))
    return std::unexpected(message(PdfError::limit));
  if (rotation % 180) std::swap(w, h);
  const double fit = std::min(width / double(w), height / double(h)) * zoom / 100;
  // Keep the logical zoom even when its raster needs to be downsampled.
  const auto scale = std::min({fit, 8192.0 / std::max(w, h),
      std::sqrt((reservation() / 4) / (double(w) * h))});
  // Round to the nearest pixel: floor alone turns e.g. 400 - epsilon
  // into 399, changing the aspect ratio even on an exact fit.
  const auto edge = [scale](double length, double bias) {
    return static_cast<unsigned>(std::max(1.0, std::floor(length * scale + bias)));
  };
  auto x = edge(w, 0.5), y = edge(h, 0.5);
  if (x * y > reservation() / 4) {
    x = edge(w, 0);
    y = edge(h, 0);
  }
  if (stop.stop_requested()) return std::unexpected("Cancelled");
  auto result = doc.render(page, x, y, rotation, stop);
  if (!result) return std::unexpected(message(result.error()));
  if (result->width != x || result->height != y) return std::unexpected(message(PdfError::render_failed));
  return std::move(*result);
}

} // namespace cgpui::pdf::detail

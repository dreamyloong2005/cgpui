#pragma once

#include "cgpui/pdf/provider.hpp"
#include "cgpui/resources/images.hpp"

namespace cgpui::pdf::detail {

constexpr std::size_t page_bytes = 16 * 1024 * 1024;
constexpr std::uint32_t max_thumbnails = 5;
constexpr std::size_t image_slots = 3 + max_thumbnails;
constexpr resources::Key thumbnail_bit = resources::Key{1} << 63;

struct Raster {
  unsigned width, height, dpi;
  int zoom, rotation;
  bool preview = false;

  [[nodiscard]] resources::Key key(std::uint32_t page) const;
  [[nodiscard]] std::size_t reservation() const;
  resources::ImageResult draw(PdfDocumentProvider& doc, resources::Key key,
                              std::stop_token stop) const;
};

Raster thumbnail_raster(int rotation);

} // namespace cgpui::pdf::detail

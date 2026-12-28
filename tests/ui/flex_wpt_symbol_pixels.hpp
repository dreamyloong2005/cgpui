#pragma once

#include "flex_wpt_boxes.hpp"
#include "grid_wpt_protocol.hpp"
#include "cgpui/renderer/svg_rasterization.hpp"

namespace flex_wpt::panel_detail {

// Sample the actual SVG asset at 16x, then average premultiplied coverage.
// Pixel boundaries at 1/16 CSS px include all authored icon path edges.
inline void symbol_pixels(std::ostream& out, const cgpui::PaintList& list, const cgpui::ImageElement& image) {
  using namespace cgpui;
  const auto& draw = list.commands().back();
  if (draw.kind != PaintCommandKind::image || image.source().kind() != ImageSourceKind::svg)
    throw std::runtime_error("missing symbol paint");
  const auto size = draw.image.bounds.size;
  const auto [w, h] = size;
  if (!(w > 0 && h > 0 && w <= 128 && h <= 128 && w == std::floor(w) && h == std::floor(h)))
    throw std::runtime_error("unsupported icon viewport");
  // Resolve the root percentage dimensions at the drawn viewport, not
  // the intrinsic fallback size, before the <use> instance is expanded.
  const auto source = image.source().svg_source();
  if (!source.starts_with("<svg ")) throw std::runtime_error("invalid SVG root");
  std::ostringstream doc;
  doc << "<svg width='" << w << "' height='" << h << "' " << source.substr(5);
  const auto xml = doc.str();
  constexpr unsigned scale = 16;
  const auto raster = rasterize_svg({.asset_id=draw.image.asset.id, .logical_size=draw.image.asset.logical_size,
      .svg_source=xml, .scale=DpiScale{scale}, .viewport_size=size});
  const auto& bitmap = raster.image.bitmap;
  if (!raster.ready() || bitmap.width != w*scale || bitmap.height != h*scale ||
      bitmap.format != ImageFormat::rgba8_unorm || bitmap.stride != bitmap.width*4)
    throw std::runtime_error("failed SVG raster");
  std::string rgba;
  for (unsigned y = 0; y < bitmap.height; y += scale) {
    for (unsigned x = 0; x < bitmap.width; x += scale) {
      unsigned sums[4] = {};
      for (unsigned j = 0; j < scale; ++j) {
        for (unsigned i = 0; i < scale; ++i) {
          const auto* pixel = bitmap.pixels.data() + (y+j)*bitmap.stride + 4*(x+i);
          for (int c = 0; c < 3; ++c) sums[c] += pixel[c]*pixel[3];
          sums[3] += pixel[3]*255;
        }
      }
      constexpr unsigned divisor = 255*scale*scale;
      for (unsigned value : sums) rgba.push_back(static_cast<char>((value + divisor/2)/divisor));
    }
  }
  out << "| " << w << ' ' << h << ' ' << grid_wpt::encode(rgba);
}

} // namespace flex_wpt::panel_detail

#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace cgpui::raster {

bool Batch::reset(std::uint32_t width, std::uint32_t height) {
  edges_.clear();
  if (!width || !height || width > 8192 || height > 8192 || width * height > 8 * 1024 * 1024) {
    bitmap = {};
    return false;
  }
  pitch_ = (width + Tile::width - 1) / Tile::width;
  edges_.resize(pitch_ * ((height + Tile::height - 1) / Tile::height));
  bitmap.width = width;
  bitmap.height = height;
  bitmap.stride = width * 4;
  bitmap.format = ImageFormat::rgba8_unorm;
  bitmap.pixels.assign(bitmap.stride * height, 0);
  return true;
}

Batch::Pixel Batch::ink(Color color) {
  if (!std::isfinite(color.r) || !std::isfinite(color.g) ||
      !std::isfinite(color.b) || !std::isfinite(color.a)) return {};
  const auto byte = [](float channel) {
    return static_cast<std::uint8_t>(std::clamp(channel, 0.0F, 1.0F) * 255 + 0.5F);
  };
  return {byte(color.r), byte(color.g), byte(color.b), byte(color.a)};
}

void Batch::over(std::uint8_t* dest, Pixel color) {
  if (color[3] == 255 || !dest[3]) {
    std::copy(color.begin(), color.end(), dest);
    return;
  }
  // Use associated color for the sum, then unassociate once. Both weights
  // are in units of 1/255² so even transparent backgrounds retain the hue.
  const unsigned src = color[3] * 255;
  const unsigned dst = dest[3] * (255 - color[3]);
  const unsigned weight = src + dst;
  for (int c = 0; c < 3; ++c)
    dest[c] = static_cast<std::uint8_t>((color[c] * src + dest[c] * dst + weight / 2) / weight);
  dest[3] = static_cast<std::uint8_t>((weight + 127) / 255);
}

Batch::Tile::Lanes& Batch::Tile::lanes(unsigned index) {
  // Never discard a slot on opaque overdraw. Each pixel can claim at most
  // one, so neither repeated joins nor later color changes grow the tile.
  auto& code = coverage[index];
  if (code < expanded) {
    if (used % page_size == 0) pages[used / page_size] = std::make_unique_for_overwrite<Page>();
    code = static_cast<std::uint8_t>(expanded + used++);
  }
  const unsigned slot = code - expanded;
  return (*pages[slot / page_size])[slot % page_size];
}

void Batch::cover(unsigned x, unsigned y, unsigned mask, Pixel color) {
  auto* dest = bitmap.pixels.data() + y * bitmap.stride + x * 4;
  auto& tile = edges_[y / Tile::height * pitch_ + x / Tile::width];
  const unsigned index = y % Tile::height * Tile::width + x % Tile::width;
  const unsigned previous = tile ? tile->coverage[index] : 0;
  if (mask == 15 && (!previous || color[3] == 255)) {
    if (previous >= Tile::expanded) tile->lanes(index).fill(color);
    else if (previous) tile->coverage[index] = 0;
    over(dest, color);
    return;
  }
  // For a solid stroke over clear the output RGB is the exact ink. Only
  // the covered lanes are missing. At joins, union them before resolving.
  if (color[3] == 255 && previous < Tile::expanded) {
    const bool same = dest[0] == color[0] && dest[1] == color[1] && dest[2] == color[2];
    if (!previous && dest[3] == 255 && same) return;
    if (previous ? same : !dest[3]) {
      if (!tile) tile = std::make_unique<Tile>();
      mask |= previous;
      tile->coverage[index] = mask == 15 ? 0 : static_cast<std::uint8_t>(mask);
      color[3] = static_cast<std::uint8_t>((std::popcount(mask) * 255 + 2) / 4);
      std::copy(color.begin(), color.end(), dest);
      return;
    }
  }

  // Different inks and translucent layers require the exact four lanes.
  // Initialize only this pixel, even when its tile was already expanded.
  if (!tile) tile = std::make_unique<Tile>();
  auto& values = tile->lanes(index);
  if (previous < Tile::expanded) {
    if (previous) {
      const Pixel ink{dest[0], dest[1], dest[2], 255};
      for (unsigned i = 0; i < values.size(); ++i)
        values[i] = previous & (1U << i) ? ink : Pixel{};
    } else if (!dest[3]) {
      // The first edge over transparency has only one hue. Keep all lanes
      // even when the resolved alpha rounds to zero: later edges need them.
      for (unsigned i = 0; i < values.size(); ++i)
        values[i] = mask & (1U << i) ? color : Pixel{};
      color[3] = static_cast<std::uint8_t>((std::popcount(mask) * color[3] + 2) / 4);
      if (!color[3]) color = {};
      std::copy(color.begin(), color.end(), dest);
      return;
    } else {
      values.fill({dest[0], dest[1], dest[2], dest[3]});
    }
  }
  unsigned alpha = 0;
  unsigned rgb[3]{};
  for (unsigned i = 0; i < values.size(); ++i) {
    auto& p = values[i];
    if (mask & (1U << i)) over(p.data(), color);
    alpha += p[3];
    for (int c = 0; c < 3; ++c) rgb[c] += p[c] * p[3];
  }
  dest[3] = static_cast<std::uint8_t>((alpha + 2) / 4);
  for (int c = 0; c < 3; ++c)
    dest[c] = dest[3] ? static_cast<std::uint8_t>((rgb[c] + alpha / 2) / alpha) : 0;
}

} // namespace cgpui::raster

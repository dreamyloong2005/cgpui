#pragma once

#include "cgpui/renderer/renderer_types.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace cgpui::raster {

// One device-pixel surface per plot. Always resolved to straight RGBA8;
// moving bitmap into an ImageAsset ends the batch until the next reset.
class Batch {
 public:
  [[nodiscard]] bool reset(std::uint32_t width, std::uint32_t height);
  void line(Point a, Point b, float width, Color color);
  void dot(Point center, float radius, Color color);
  void triangle(Point a, Point b, Point c, Color color);
  DecodedImageBitmap bitmap;

 private:
  using Pixel = std::array<std::uint8_t, 4>;
  // Four rotated subpixel locations. A single resolved alpha is not enough
  // to composite two primitives covering complementary halves of a pixel.
  static constexpr std::array<Point, 4> samples{{
      {0.125F, 0.375F}, {0.375F, 0.875F}, {0.625F, 0.125F}, {0.875F, 0.625F}}};
  struct Tile {
    // Pair two 8x8 regions. A byte holds 0 (uniform bitmap pixel),
    // 1..14 (solid ink over clear), or 15 + permanent lane slot.
    static constexpr unsigned width = 16, height = 8;
    static constexpr std::uint8_t expanded = 15;
    using Lanes = std::array<Pixel, 4>;
    static constexpr unsigned page_size = 64;
    static_assert(width * height == 2 * page_size && expanded + 2 * page_size <= 256);
    using Page = std::array<Lanes, page_size>;
    std::array<std::uint8_t, width * height> coverage{};
    std::uint8_t used = 0;
    std::array<std::unique_ptr<Page>, 2> pages;
    Lanes& lanes(unsigned index);
  };
  std::vector<std::unique_ptr<Tile>> edges_;
  std::uint32_t pitch_ = 0;

  static Pixel ink(Color color);
  static void over(std::uint8_t* dest, Pixel color);
  void cover(unsigned x, unsigned y, unsigned mask, Pixel color);
};

} // namespace cgpui::raster

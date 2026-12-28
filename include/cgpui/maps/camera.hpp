#pragma once

#include "cgpui/core/geometry.hpp"

#include <vector>

namespace cgpui::maps {

struct Geo {
  double lon = 0;
  double lat = 0;
  bool operator==(const Geo&) const = default;
};

struct TileId {
  unsigned z, x, y;
  bool operator==(const TileId&) const = default;
  [[nodiscard]] constexpr bool valid() const {
    return z <= 20 && x < (1U << z) && y < (1U << z);
  }
};

struct TilePlacement {
  TileId id;
  Rect bounds;
  bool visible;
};

// Web Mercator, XYZ tiles of 256 logical pixels at integer zoom levels.
class MapCamera {
 public:
  // Width and height may not exceed 12,288 logical pixels; absolute origins
  // are limited to 1,048,576. Invalid layouts clear only the viewport.
  void layout(Rect bounds);
  [[nodiscard]] Rect bounds() const;
  // Wrap longitude to [-180, 180), clamp latitude to Mercator limits and
  // zoom to [0, 20]. Returns true for any finite input.
  bool set(Geo center, double zoom);
  [[nodiscard]] Geo center() const;
  [[nodiscard]] double zoom() const;
  [[nodiscard]] double world_width() const;
  // Window coordinates. Project selects the nearest horizontal world copy.
  [[nodiscard]] Point project(Geo geo) const;
  [[nodiscard]] Geo unproject(Point point) const;
  bool zoom_at(double delta, Point anchor);
  // Content moves with the pointer. Returns false for no change.
  bool drag(Point delta);
  // floor(zoom) tiles in row order. Repeated worlds share IDs. Overscan
  // is in tile rings, capped at four; prefetch-only placements are not visible.
  [[nodiscard]] std::vector<TilePlacement> tiles(unsigned overscan = 0) const;

 private:
  Rect bounds_{};
  double x_ = 0.5;
  double y_ = 0.5;
  double zoom_ = 0;
};

} // namespace cgpui::maps

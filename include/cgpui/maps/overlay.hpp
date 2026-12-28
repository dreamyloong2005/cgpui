#pragma once

#include "cgpui/maps/camera.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cgpui::raster { class Batch; }

namespace cgpui::maps {

enum class Shape { marker, line, region };

struct Feature {
  std::uint64_t id;
  Shape shape;
  std::string name;
  std::vector<Geo> points;
  Color color;
};

struct OverlayLabel {
  std::uint64_t id;
  std::string name;
  Point anchor;
  Rect bounds;
};

struct OverlayItem {
  std::uint64_t id;
  Shape shape;
  std::string name;
  Rect bounds;
};

class OverlayLayer {
 public:
  // Unique nonzero IDs. Edges take the short route around the globe;
  // paths span at most one world. Regions are simple rings without holes,
  // at most 256 vertices, with an optional repeated end.
  [[nodiscard]] bool add(Feature feature);
  void clear();
  void layout(const MapCamera& camera);
  // Logical window coordinates. Each visible world copy has its own
  // semantic item, even if its marker label was hidden by a collision.
  [[nodiscard]] std::span<const OverlayItem> visible() const;
  [[nodiscard]] std::span<const OverlayLabel> labels() const;
  [[nodiscard]] std::optional<std::uint64_t> pick(Point point) const;
  // The batch origin is the camera's top left corner. Paint labels after
  // compositing this transparent surface.
  void draw(raster::Batch& batch, float scale) const;

 private:
  struct Stored {
    std::uint64_t id;
    Shape shape;
    std::string name;
    Color color;
    std::vector<std::array<double, 2>> points;
    std::vector<std::array<std::size_t, 3>> triangles;
  };
  struct Path {
    std::size_t index;
    std::vector<Point> points;
  };
  void place_labels();
  Rect view_{};
  std::vector<Stored> features_;
  std::vector<Path> paths_;
  std::vector<OverlayItem> visible_;
  std::vector<OverlayLabel> labels_;
};

} // namespace cgpui::maps

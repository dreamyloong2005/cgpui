#pragma once

#include "cgpui/maps/overlay.hpp"
#include "cgpui/maps/tiles.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace cgpui::maps {

// Rules paint in order. "*" matches all source layers. A nonempty key
// requires an exact string property match; numbers are never stringified.
struct VectorRule {
  std::string layer;
  Shape shape = Shape::region;
  Color color;
  float size = 1; // marker radius or line width in tile pixels, (0, 64]
  unsigned min_zoom = 0, max_zoom = 20; // inclusive
  std::string key, value;
};

struct VectorStyle {
  Color background;
  std::vector<VectorRule> rules; // at most 64
};

// Uncompressed MVT v2, at most 1 MiB. Returns a straight-alpha RGBA8
// 256 x 256 tile. A zero-byte protobuf represents an empty tile. Unsupported
// types, malformed commands or exceeded budgets reject the whole tile.
// Checks winding and hole bounds, not polygon simplicity or containment.
[[nodiscard]] std::expected<DecodedImageBitmap, std::string>
render_vector_tile(TileId id, std::span<const std::uint8_t> bytes,
                   const VectorStyle& style, std::stop_token stop = {});

// An immutable style and trusted, fixed local XYZ directory: z/x/y.mvt.
// Empty paths, missing attribution and invalid styles throw invalid_argument.
class VectorSource final : public TileSource {
 public:
  VectorSource(std::filesystem::path root, std::string attribution, VectorStyle style);
  [[nodiscard]] std::expected<DecodedImageBitmap, std::string>
  load(TileId id, std::stop_token stop) const override;
  [[nodiscard]] std::string attribution() const override;

 private:
  std::filesystem::path root_;
  std::string credit_;
  VectorStyle style_;
};

} // namespace cgpui::maps

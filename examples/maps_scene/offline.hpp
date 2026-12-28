#pragma once

#include "cgpui/maps/tiles.hpp"

namespace lab::maps {

// A fictional archipelago. No I/O, shared mutable state or UI dependencies.
class Offline final : public cgpui::maps::TileSource {
 public:
  [[nodiscard]] std::expected<cgpui::DecodedImageBitmap, std::string>
  load(cgpui::maps::TileId id, std::stop_token stop) const override;
  [[nodiscard]] std::string attribution() const override;
};

} // namespace lab::maps

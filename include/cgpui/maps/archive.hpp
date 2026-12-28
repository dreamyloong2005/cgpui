#pragma once

#include "cgpui/maps/tiles.hpp"

#include <memory>

namespace cgpui::maps {

// A trusted, immutable ZIP32 of 1..65534 stored z/x/y.png entries. No
// directories, encryption, data descriptors or split archives. The central
// directory is limited to 8 MiB and each encoded PNG to 1 MiB.
// Invalid paths, missing credits and unsupported indexes throw invalid_argument.
// Each load checks its local header and CRC without extracting files.
class ArchiveSource final : public TileSource {
 public:
  explicit ArchiveSource(std::filesystem::path file, std::string attribution);
  [[nodiscard]] std::expected<DecodedImageBitmap, std::string>
  load(TileId id, std::stop_token stop) const override;
  [[nodiscard]] std::string attribution() const override;

 private:
  struct Index;
  std::shared_ptr<const Index> index_;
  std::string credit_;
};

} // namespace cgpui::maps

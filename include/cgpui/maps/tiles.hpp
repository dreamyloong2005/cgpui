#pragma once

#include "cgpui/maps/camera.hpp"
#include "cgpui/renderer/renderer_types.hpp"

#include <expected>
#include <filesystem>
#include <stop_token>
#include <string>

namespace cgpui::maps {

struct TilePolicy {
  unsigned lifetime_seconds = 0; // whole in-memory snapshot; 0 imposes no source limit
  bool prefetch = true;
};

// Called from worker threads. Implementations return tightly packed 256 x 256
// RGBA8 images and should stop promptly when the request is cancelled.
class TileSource {
 public:
  virtual ~TileSource() = default;
  [[nodiscard]] virtual std::expected<DecodedImageBitmap, std::string>
  load(TileId id, std::stop_token stop) const = 0;
  [[nodiscard]] virtual std::string attribution() const = 0;
  // Read once by Map. Applications can tighten but not extend the lifetime.
  [[nodiscard]] virtual TilePolicy policy() const;
};

// A trusted local XYZ directory: root/z/x/y.png (1 MiB per encoded tile).
// Empty roots and credits throw invalid_argument. No online fallback.
class DirectorySource final : public TileSource {
 public:
  explicit DirectorySource(std::filesystem::path root, std::string attribution);
  [[nodiscard]] std::expected<DecodedImageBitmap, std::string>
  load(TileId id, std::stop_token stop) const override;
  [[nodiscard]] std::string attribution() const override;

 private:
  std::filesystem::path root_;
  std::string credit_;
};

} // namespace cgpui::maps

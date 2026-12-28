#pragma once

#include "cgpui/core/error.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace cgpui {

namespace detail { struct SceneAtlas; }

// G1 opaque base color. Top row first, tightly packed RGBA8 UNORM, alpha
// 255. Source edges are limited to 2048 pixels. No device handles or I/O.
class SceneTexture final {
 public:
  using Handle = std::shared_ptr<const SceneTexture>;
  [[nodiscard]] static Result<Handle> create(std::uint32_t width, std::uint32_t height,
                                             std::vector<std::uint8_t> rgba);
  SceneTexture(const SceneTexture&) = delete;
  SceneTexture& operator=(const SceneTexture&) = delete;

  const std::uint32_t width, height;
  const std::vector<std::uint8_t> rgba;

 private:
  friend struct detail::SceneAtlas;
  SceneTexture(std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t> rgba);
};

} // namespace cgpui

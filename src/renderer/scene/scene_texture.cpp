#include "cgpui/renderer/scene_texture.hpp"

#include <utility>

namespace cgpui {

SceneTexture::SceneTexture(std::uint32_t w, std::uint32_t h, std::vector<std::uint8_t> bytes)
    : width(w), height(h), rgba(std::move(bytes)) {}

Result<SceneTexture::Handle> SceneTexture::create(std::uint32_t w, std::uint32_t h,
                                                 std::vector<std::uint8_t> bytes) {
  if (w > 2048 || h > 2048 || bytes.capacity() > 2048u * 2048 * 4)
    return std::unexpected(Error{ErrorCode::asset_too_large, "scene texture exceeds source budget"});
  if (!w || !h || bytes.size() != w * h * 4)
    return std::unexpected(Error{ErrorCode::invalid_argument, "expected tightly packed RGBA8 scene texture"});
  for (std::size_t i = 3; i < bytes.size(); i += 4)
    if (bytes[i] != 255)
      return std::unexpected(Error{ErrorCode::invalid_argument, "scene texture must be opaque"});
  return Handle(new SceneTexture(w, h, std::move(bytes)));
}

} // namespace cgpui

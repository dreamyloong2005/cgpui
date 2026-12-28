#pragma once

#include "cgpui/renderer/scene_pass.hpp"

#include <span>

namespace cgpui::detail {

struct SceneAtlas {
  static Result<SceneTexture::Handle> pack(std::span<SceneVertex> vertices,
                                         std::span<const std::uint32_t> indices,
                                         std::span<const SceneTexture::Handle> textures);
};

} // namespace cgpui::detail

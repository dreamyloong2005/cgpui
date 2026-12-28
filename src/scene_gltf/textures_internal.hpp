#pragma once

#include "json_internal.hpp"
#include "cgpui/renderer/scene_pass.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace cgpui::scene3d::gltf {

// Validated against the unpadded buffer in accessors.cpp. Image views are
// claimed after geometric accessors so the two purposes cannot overlap.
struct BufferView {
  std::uint32_t start, length, stride, target;
  bool used = false;
};

std::vector<SceneTexture::Handle> read_textures(const Json& root, std::span<const std::uint8_t> binary,
                                                std::span<BufferView> views, const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

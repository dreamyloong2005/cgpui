#pragma once

#include "cgpui/scene3d/gltf.hpp"

namespace cgpui::scene3d::gltf {

inline constexpr std::size_t max_json_bytes = 2 * 1024 * 1024;
inline constexpr std::size_t max_buffer_bytes = 16 * 1024 * 1024;

std::vector<Mesh> document(std::string_view json, std::span<const std::uint8_t> binary,
                           std::string_view external_name, bool embedded, const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

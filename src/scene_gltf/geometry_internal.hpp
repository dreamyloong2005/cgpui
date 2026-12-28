#pragma once

#include "json_internal.hpp"
#include "cgpui/scene3d/model.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace cgpui::scene3d::gltf {

inline constexpr std::uint32_t geometry_table_limit = 4096;
inline constexpr std::uint32_t geometry_vertex_limit = 262144;
inline constexpr std::uint32_t geometry_index_limit = 786432;

enum class Kind { index, vec3, vec2 };

// A range checked slice of the container, valid only during geometry().
// Only unsigned SCALAR indices have nonzero index_width.
struct Accessor {
  std::span<const std::uint8_t> data;
  std::uint32_t count;
  std::uint32_t stride;
  std::uint32_t index_width;
  Kind kind;
  const Json* minimum;
  const Json* maximum;
  bool used = false;
};

struct Material {
  std::array<float, 3> color{1, 1, 1};
  SceneTexture::Handle texture;
};

struct GeometryInput {
  std::vector<Accessor> accessors;
  std::vector<Material> materials;
};

GeometryInput geometry_input(const Json& root, std::span<const std::uint8_t> binary,
                             const std::stop_token& stop);
std::vector<Material> read_materials(const Json& root, std::span<const SceneTexture::Handle> textures,
                                     const std::stop_token& stop);
void append_vertices(Mesh& mesh, const Accessor& positions, const Accessor& normals,
                     const Accessor* uv, const std::array<float, 3>& color, std::uint32_t texture,
                     const std::stop_token& stop);
void append_indices(Mesh& mesh, const Accessor* indices, std::uint32_t base, std::uint32_t vertex_count,
                    const std::stop_token& stop);
std::vector<Mesh> geometry(const Json& root, std::span<const std::uint8_t> binary,
                           const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

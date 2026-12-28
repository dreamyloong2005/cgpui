#include "../scene_submission_internal.hpp"
#include "atlas_internal.hpp"
#include "programs_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui {

struct ScenePass::Geometry {
  SceneTexture::Handle atlas;
  bool textured;
  std::vector<SceneVertex> vertices;
  std::vector<std::uint32_t> indices;
};

namespace {

bool component(float v) { return v >= 0 && v <= 1; }
bool bounded(float v) { return std::abs(v) <= 1.0e8F; }

bool valid_vertex(const SceneVertex& vertex) {
  const auto [x, y, z] = vertex.normal;
  return std::abs(x * x + y * y + z * z - 1) <= 0.005F &&
         std::ranges::all_of(vertex.position, bounded) &&
         std::ranges::all_of(vertex.uv, component) &&
         std::ranges::all_of(vertex.color, component);
}

auto invalid(const char* reason) {
  return std::unexpected(Error{ErrorCode::invalid_argument, reason});
}

} // namespace

ScenePass::ScenePass(std::shared_ptr<const Geometry> geometry, Matrix matrix, Color background)
    : storage_(std::move(geometry)), atlas(storage_->atlas), textured(storage_->textured),
      vertices(storage_->vertices), indices(storage_->indices),
      clip_from_world(matrix), clear(background), programs_(detail::scene_programs()) {}

Result<ScenePass::Handle> ScenePass::create(std::vector<SceneVertex> vertices,
    std::vector<std::uint32_t> indices, Matrix matrix, Color clear,
    std::vector<SceneTexture::Handle> textures) {
  constexpr std::size_t limit = 262144;
  if (vertices.capacity() > limit || indices.capacity() > limit * 3)
    return std::unexpected(Error{ErrorCode::asset_too_large, "scene mesh storage exceeds G1 budget"});
  if (vertices.empty() || indices.empty() || indices.size() % 3 ||
      !std::ranges::all_of(indices, [&](auto index) { return index < vertices.size(); }))
    return invalid("scene requires complete in-range indexed triangles");
  if (!component(clear.r) || !component(clear.g) || !component(clear.b) || clear.a != 1 ||
      !std::ranges::all_of(vertices, valid_vertex))
    return invalid("scene requires finite positions, unit normals, opaque colors and UVs in [0,1]");
  if (!std::ranges::all_of(matrix, bounded)) return invalid("invalid scene projection");
  auto atlas = detail::SceneAtlas::pack(vertices, indices, textures);
  if (!atlas) return std::unexpected(atlas.error());
  auto geometry = std::make_shared<const Geometry>(Geometry{
      std::move(*atlas), !textures.empty(), std::move(vertices), std::move(indices)});
  return Handle(new ScenePass(std::move(geometry), matrix, clear));
}

Result<ScenePass::Handle> ScenePass::with_camera(Matrix matrix) const {
  if (!std::ranges::all_of(matrix, bounded)) return invalid("invalid scene projection");
  return Handle(new ScenePass(storage_, matrix, clear));
}

std::uint64_t ScenePass::renders() const { return renders_.load(std::memory_order_relaxed); }
std::uint64_t ScenePass::reuses() const { return reuses_.load(std::memory_order_relaxed); }
std::uint64_t ScenePass::texture_uploads() const {
  return texture_uploads_.load(std::memory_order_relaxed);
}

} // namespace cgpui

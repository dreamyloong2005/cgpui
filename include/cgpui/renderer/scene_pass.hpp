#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/core/geometry.hpp"
#include "cgpui/renderer/scene_texture.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace cgpui {

namespace detail {
struct ScenePrograms;
struct SceneSubmission;
}

struct SceneVertex {
  std::array<float, 3> position;
  std::array<float, 3> normal;
  std::array<float, 3> color;
  std::array<float, 2> uv{}; // top-left origin, in [0,1]
  std::uint32_t texture = 0; // one-based; 0 is untextured. Same for all three corners.
};

// G1: fixed opaque triangle pass, not a general command buffer. Projection
// is row-major, clip Y up, depth [0,w]. Reuse requires the same live pass
// and physical extent on the same device, not just an image ID.
class ScenePass final {
  struct Geometry;
  const std::shared_ptr<const Geometry> storage_;

 public:
  using Handle = std::shared_ptr<const ScenePass>;
  using Matrix = std::array<float, 16>;

  [[nodiscard]] static Result<Handle> create(std::vector<SceneVertex> vertices,
      std::vector<std::uint32_t> indices, Matrix clip_from_world, Color clear,
      std::vector<SceneTexture::Handle> textures = {});
  [[nodiscard]] Result<Handle> with_camera(Matrix clip_from_world) const;
  ScenePass(const ScenePass&) = delete;
  ScenePass& operator=(const ScenePass&) = delete;

  // Submitted UVs address this immutable atlas, not the input textures.
  // Plain scenes share a single white texel. A camera change shares both.
  const SceneTexture::Handle atlas;
  const bool textured;
  const std::vector<SceneVertex>& vertices;
  const std::vector<std::uint32_t>& indices;
  const Matrix clip_from_world;
  const Color clear;

  // Counts from successfully submitted backend work, not paint commands.
  [[nodiscard]] std::uint64_t renders() const;
  [[nodiscard]] std::uint64_t reuses() const;
  [[nodiscard]] std::uint64_t texture_uploads() const; // excludes the plain fallback

 private:
  friend struct detail::SceneSubmission;
  const detail::ScenePrograms& programs_;
  ScenePass(std::shared_ptr<const Geometry> geometry, Matrix matrix, Color background);
  mutable std::atomic<std::uint64_t> renders_{0}, reuses_{0}, texture_uploads_{0};
};

} // namespace cgpui

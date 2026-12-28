#pragma once

#include "cgpui/renderer/scene_pass.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace cgpui::scene3d {

// Per-object indices are local to this vertex array. IDs must be nonzero
// and unique within the view; vertices use the renderer's world space.
struct Mesh {
  std::uint32_t id = 0;
  std::vector<SceneVertex> vertices;
  std::vector<std::uint32_t> indices;
  // SceneVertex::texture is local to this mesh. Share handles across meshes.
  std::vector<SceneTexture::Handle> textures;
};

// Camera-independent, immutable CPU data. Validation, object ranges and
// atlas construction can run on a worker without a window or GPU device.
class PreparedModel final {
 public:
  using Handle = std::shared_ptr<const PreparedModel>;
  [[nodiscard]] static Result<Handle> create(std::vector<Mesh> meshes,
                                             Color clear = {0.04F, 0.06F, 0.1F, 1});
  PreparedModel(const PreparedModel&) = delete;
  PreparedModel& operator=(const PreparedModel&) = delete;
  [[nodiscard]] std::size_t mesh_count() const;
  [[nodiscard]] std::size_t triangle_count() const;
  // Retained payload capacity; excludes allocator overhead and GPU resources.
  [[nodiscard]] std::size_t retained_bytes() const;

 private:
  friend class SceneView;
  struct ObjectRun {
    std::uint32_t id;
    std::size_t index_end;
  };
  PreparedModel(ScenePass::Handle pass, std::vector<ObjectRun> objects);
  const ScenePass::Handle pass_;
  const std::vector<ObjectRun> objects_;
};

} // namespace cgpui::scene3d

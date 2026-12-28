#include "view_internal.hpp"

#include <algorithm>
#include <unordered_set>
#include <utility>

namespace cgpui::scene3d {

PreparedModel::PreparedModel(ScenePass::Handle pass, std::vector<ObjectRun> objects)
    : pass_(std::move(pass)), objects_(std::move(objects)) {}

std::size_t PreparedModel::mesh_count() const { return objects_.size(); }
std::size_t PreparedModel::triangle_count() const { return pass_->indices.size() / 3; }
std::size_t PreparedModel::retained_bytes() const {
  return pass_->vertices.capacity() * sizeof(SceneVertex) + pass_->indices.capacity() * sizeof(std::uint32_t)
       + objects_.capacity() * sizeof(ObjectRun) + pass_->atlas->rgba.capacity();
}

Result<PreparedModel::Handle> PreparedModel::create(std::vector<Mesh> meshes, Color clear) {
  constexpr std::size_t vertex_limit = 262144;
  constexpr std::size_t index_limit = 786432;
  const auto invalid = [](const char* msg) { return std::unexpected(Error{ErrorCode::invalid_argument, msg}); };
  if (meshes.empty() || meshes.size() > index_limit / 3) return invalid("invalid mesh count");
  std::unordered_set<std::uint32_t> ids;
  std::size_t vertex_count = 0, index_count = 0;
  for (const auto& mesh : meshes) {
    if (!mesh.id || !ids.insert(mesh.id).second || mesh.vertices.size() < 3 || mesh.textures.size() > 16 ||
        mesh.indices.empty() || mesh.indices.size() % 3 ||
        mesh.vertices.size() > vertex_limit - vertex_count ||
        mesh.indices.size() > index_limit - index_count) return invalid("invalid mesh ID, geometry or budget");
    vertex_count += mesh.vertices.size();
    index_count += mesh.indices.size();
  }

  // The renderer gets one immutable geometry stream. Keep only object
  // boundaries for CPU picking; do not retain a second editable scene.
  std::vector<SceneVertex> vertices;
  std::vector<std::uint32_t> indices;
  std::vector<ObjectRun> objects;
  std::vector<SceneTexture::Handle> textures;
  vertices.reserve(vertex_count);
  indices.reserve(index_count);
  objects.reserve(meshes.size());
  for (const auto& mesh : meshes) {
    const auto base = static_cast<std::uint32_t>(vertices.size());
    for (const auto index : mesh.indices) {
      // An out-of-range local index could otherwise hit the next mesh.
      if (index >= mesh.vertices.size()) return invalid("index outside local mesh");
      indices.push_back(base + index);
    }
    // Remap the mesh-local texture table by immutable handle identity.
    std::array<std::uint32_t, 17> remap{};
    for (std::size_t i = 0; i < mesh.textures.size(); ++i) {
      const auto& texture = mesh.textures[i];
      if (!texture) return invalid("missing mesh texture");
      const auto it = std::ranges::find(textures, texture);
      remap[i + 1] = static_cast<std::uint32_t>(it - textures.begin()) + 1;
      if (it == textures.end()) {
        if (textures.size() == 16) return invalid("too many mesh textures");
        textures.push_back(texture);
      }
    }
    for (auto vertex : mesh.vertices) {
      if (vertex.texture > mesh.textures.size()) return invalid("texture outside local mesh");
      vertex.texture = remap[vertex.texture];
      vertices.push_back(vertex);
    }
    objects.push_back({mesh.id, indices.size()});
  }

  auto pass = ScenePass::create(std::move(vertices), std::move(indices),
                                detail::projection({}, 1), clear, std::move(textures));
  if (!pass) return std::unexpected(pass.error());
  return Handle(new PreparedModel(std::move(*pass), std::move(objects)));
}

bool SceneView::set_meshes(std::vector<Mesh> meshes, Color clear) {
  if (!state_->image.value) return false;
  auto model = PreparedModel::create(std::move(meshes), clear);
  return model && set_model(std::move(*model));
}

bool SceneView::set_model(PreparedModel::Handle model) {
  auto& s = *state_;
  if (!s.image.value || !model) return false;
  auto pass = model->pass_->with_camera(detail::projection(s.camera, s.aspect));
  if (!pass) return false;
  s.pass = std::move(*pass);
  s.model = std::move(model);
  s.selected_index.reset();
  if (s.drag) s.drag->retired = true;
  return true;
}

} // namespace cgpui::scene3d

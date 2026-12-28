#include "geometry_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {
namespace {

struct Budget {
  std::uint32_t vertices = geometry_vertex_limit;
  std::uint32_t indices = geometry_index_limit;
};

const Accessor& reference(std::vector<Accessor>& table, const Json& field, Kind kind) {
  const auto id = field.index();
  if (id >= table.size()) invalid("primitive references a missing accessor");
  auto& entry = table[id];
  if (entry.kind != kind) invalid("accessor type does not match primitive use");
  entry.used = true;
  return entry;
}

Material material_for(const Json& primitive, const std::vector<Material>& materials) {
  const auto* field = primitive.find("material");
  if (!field) return {};
  const auto id = field->index();
  if (id >= materials.size()) invalid("primitive references a missing material");
  return materials[id];
}

std::uint32_t slot_for(Mesh& mesh, const SceneTexture::Handle& texture) {
  if (!texture) return 0;
  const auto found = std::ranges::find(mesh.textures, texture);
  if (found != mesh.textures.end()) return 1 + static_cast<std::uint32_t>(found - mesh.textures.begin());
  mesh.textures.push_back(texture);
  return static_cast<std::uint32_t>(mesh.textures.size());
}

void append_primitive(Mesh& mesh, const Json& primitive, GeometryInput& input,
                      Budget& remaining, const std::stop_token& stop) {
  check_cancelled(stop);
  primitive.keys({"attributes", "indices", "mode", "material"});
  if (const auto* mode = primitive.find("mode"); mode && mode->index() != 4)
    invalid("only TRIANGLES primitives are supported");
  const auto& attributes = primitive.at("attributes");
  attributes.keys({"POSITION", "NORMAL", "TEXCOORD_0"});
  auto& table = input.accessors;
  const auto& positions = reference(table, attributes.at("POSITION"), Kind::vec3);
  const auto& normals = reference(table, attributes.at("NORMAL"), Kind::vec3);
  const auto* texcoord = attributes.find("TEXCOORD_0");
  const auto* uv = texcoord ? &reference(table, *texcoord, Kind::vec2) : nullptr;
  if (positions.count < 3 || positions.count != normals.count || (uv && uv->count != positions.count))
    invalid("triangle attributes require matching vertex counts");
  if (!positions.minimum || !positions.maximum) invalid("POSITION requires min and max");
  const auto* field = primitive.find("indices");
  const auto* indices = field ? &reference(table, *field, Kind::index) : nullptr;
  const auto count = indices ? indices->count : positions.count;
  if (count % 3) invalid("incomplete triangle primitive");
  const auto material = material_for(primitive, input.materials);
  if (bool(material.texture) != bool(uv)) invalid("TEXCOORD_0 must match baseColorTexture");

  // A tiny JSON primitive can reuse a large accessor. Charge the expanded
  // vertex/index counts before reading any binary elements or allocating.
  if (positions.count > remaining.vertices || count > remaining.indices)
    too_large("expanded mesh exceeds geometry budget");
  remaining.vertices -= positions.count;
  remaining.indices -= count;
  const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
  append_vertices(mesh, positions, normals, uv, material.color, slot_for(mesh, material.texture), stop);
  append_indices(mesh, indices, base, positions.count, stop);
}

} // namespace

std::vector<Mesh> geometry(const Json& root, std::span<const std::uint8_t> binary,
                           const std::stop_token& stop) {
  const auto& meshes = root.at("meshes").array();
  if (meshes.size() > geometry_table_limit) too_large("too many meshes");
  if (meshes.empty()) invalid("empty mesh table");
  auto input = geometry_input(root, binary, stop);
  Budget remaining;
  std::vector<Mesh> result;
  result.reserve(meshes.size());
  for (const auto& entry : meshes) {
    entry.keys({"name", "primitives"});
    if (const auto* name = entry.find("name")) (void)name->text();
    const auto& primitives = entry.at("primitives").array();
    if (primitives.empty()) invalid("mesh has no primitives");
    if (primitives.size() > remaining.vertices / 3 || primitives.size() > remaining.indices / 3)
      too_large("too many triangle primitives");
    auto& mesh = result.emplace_back();
    mesh.id = static_cast<std::uint32_t>(result.size());
    for (const auto& primitive : primitives) append_primitive(mesh, primitive, input, remaining, stop);
  }
  if (std::ranges::any_of(input.accessors, [](const Accessor& a) { return !a.used; }))
    invalid("unreferenced mesh accessor");
  return result;
}

} // namespace cgpui::scene3d::gltf

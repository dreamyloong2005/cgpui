#include "nodes_internal.hpp"
#include "geometry_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {

std::vector<Transform> mesh_transforms(const Json& root, const std::stop_token& stop) {
  const auto& scenes = root.at("scenes").array();
  if (scenes.size() != 1 || (root.find("scene") && root.at("scene").index() != 0))
    invalid("expected one glTF scene");
  const auto& scene = scenes.front();
  scene.keys({"nodes", "name"});
  if (const auto* name = scene.find("name")) (void)name->text();
  const auto& roots = scene.at("nodes").array();
  const auto& nodes = root.at("nodes").array();
  const auto count = root.at("meshes").array().size();
  if (count > geometry_table_limit || nodes.size() > geometry_table_limit)
    too_large("too many glTF meshes or nodes");
  if (!count || roots.empty() || nodes.empty()) invalid("empty glTF scene");

  // Keep the mesh table order (and thus picking IDs) independent of traversal
  // order. Mark nodes before descending to reject cycles and shared children.
  std::vector<Transform> transforms(count);
  std::vector<bool> seen_nodes(nodes.size()), seen_meshes(count);
  const auto visit = [&](auto&& self, const Json& ref, const Transform& parent, unsigned depth) -> void {
    check_cancelled(stop);
    const auto index = ref.index();
    if (index >= nodes.size() || seen_nodes[index]) invalid("invalid or repeated glTF node");
    if (depth > 64) too_large("glTF scene exceeds 64 node levels");
    seen_nodes[index] = true;
    const auto& node = nodes[index];
    node.keys({"name", "mesh", "children", "translation", "rotation", "scale", "matrix"});
    if (const auto* name = node.find("name")) (void)name->text();
    const auto world = compose(parent, local_transform(node));
    if (const auto* field = node.find("mesh")) {
      const auto mesh = field->index();
      if (mesh >= count || seen_meshes[mesh]) invalid("invalid or repeated glTF mesh");
      seen_meshes[mesh] = true;
      transforms[mesh] = world;
    }
    if (const auto* field = node.find("children")) {
      const auto& children = field->array();
      if (children.empty()) invalid("empty glTF children array");
      for (const auto& child : children) self(self, child, world, depth + 1);
    }
  };
  for (const auto& ref : roots) visit(visit, ref, Transform{}, 1);
  if (std::ranges::find(seen_nodes, false) != seen_nodes.end() ||
      std::ranges::find(seen_meshes, false) != seen_meshes.end())
    invalid("unreachable glTF node or mesh");
  return transforms;
}

} // namespace cgpui::scene3d::gltf

#pragma once

#include "json_internal.hpp"
#include "cgpui/scene3d/model.hpp"

#include <array>
#include <vector>

namespace cgpui::scene3d::gltf {

// Column vectors throughout: parent * local, not the row-major projection
// passed to G1. A composed basis can contain shear even for valid TRS nodes.
struct Transform {
  using Vector = std::array<double, 3>;
  using Basis = std::array<Vector, 3>;
  Basis axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  Vector origin{};
};

std::vector<Transform> mesh_transforms(const Json& root, const std::stop_token& stop);
Transform local_transform(const Json& node);
Transform compose(const Transform& parent, const Transform& local);
void bake_transform(Mesh& mesh, const Transform& world, const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

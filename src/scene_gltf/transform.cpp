#include "nodes_internal.hpp"

#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::scene3d::gltf {
namespace {
using Basis = Transform::Basis;
using Vec = Transform::Vector;

double dot(const Vec& a, const Vec& b) {
  return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

Vec cross(const Vec& a, const Vec& b) {
  return {a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]};
}

bool has_area(const Mesh& mesh, std::size_t i) {
  const auto& a = mesh.vertices[mesh.indices[i]].position;
  const auto& b = mesh.vertices[mesh.indices[i + 1]].position;
  const auto& c = mesh.vertices[mesh.indices[i + 2]].position;
  Vec ab, ac;
  for (std::size_t j = 0; j < 3; ++j) {
    ab[j] = double(b[j]) - a[j];
    ac[j] = double(c[j]) - a[j];
  }
  // No epsilon or float area threshold: tiny representable faces are legal.
  return cross(ab, ac) != Vec{};
}

template<class T>
Vec multiply(const Basis& axes, const std::array<T, 3>& v, Vec offset = {}) {
  for (std::size_t i = 0; i < 3; ++i)
    offset[i] += axes[0][i]*v[0] + axes[1][i]*v[1] + axes[2][i]*v[2];
  return offset;
}

void check_range(const Vec& v) {
  for (const auto n : v)
    if (!std::isfinite(n) || std::abs(n) > 1e8) invalid("glTF world coordinate exceeds limit");
}

void validate(const Transform& transform, bool local) {
  check_range(transform.origin);
  const auto& axes = transform.axes;
  Vec lengths;
  for (std::size_t i = 0; i < 3; ++i) {
    check_range(axes[i]);
    lengths[i] = std::sqrt(dot(axes[i], axes[i]));
    if (lengths[i] < std::numeric_limits<float>::min()) invalid("degenerate glTF transform axis");
    // A local matrix must decompose to TRS. Rotation under a nonuniform
    // parent scale can legitimately produce non-orthogonal world axes.
    if (local) for (std::size_t j = 0; j < i; ++j)
      if (std::abs(dot(axes[i], axes[j])) > 1e-5 * lengths[i] * lengths[j])
        invalid("glTF node matrix contains shear");
  }
  const auto volume = std::abs(dot(axes[0], cross(axes[1], axes[2])));
  if (volume <= 1e-12 * lengths[0] * lengths[1] * lengths[2])
    invalid("numerically singular glTF transform");
}

} // namespace

Transform compose(const Transform& parent, const Transform& local) {
  validate(local, true);
  Transform world;
  world.origin = multiply(parent.axes, local.origin, parent.origin);
  for (std::size_t i = 0; i < 3; ++i) world.axes[i] = multiply(parent.axes, local.axes[i]);
  validate(world, false);
  return world;
}

void bake_transform(Mesh& mesh, const Transform& world, const std::stop_token& stop) {
  check_cancelled(stop);
  if (world.axes == Transform{}.axes && world.origin == Vec{}) return;
  const auto& [x, y, z] = world.axes;
  // Cofactors are det(M) * inverse-transpose(M). Normalization removes
  // the absolute determinant, but a mirrored basis still needs its sign.
  const Basis cofactors{cross(y, z), cross(z, x), cross(x, y)};
  const bool mirrored = dot(x, cofactors[0]) < 0;
  // An invertible transform can still collapse a face when world positions
  // round to float. Preserve just one bit per face, not a second vertex list.
  std::vector<bool> had_area;
  had_area.reserve(mesh.indices.size() / 3);
  for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
    if (i % 3072 == 0) check_cancelled(stop);
    had_area.push_back(has_area(mesh, i));
  }
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
    if (i % 1024 == 0) check_cancelled(stop);
    auto& vertex = mesh.vertices[i];
    const auto point = multiply(world.axes, vertex.position, world.origin);
    check_range(point);
    const auto normal = multiply(cofactors, vertex.normal);
    const auto length = std::sqrt(dot(normal, normal));
    if (!std::isfinite(length) || length == 0) invalid("degenerate glTF transformed normal");
    const auto factor = (mirrored ? -1 : 1) / length;
    for (std::size_t j = 0; j < 3; ++j) {
      vertex.position[j] = static_cast<float>(point[j]);
      vertex.normal[j] = static_cast<float>(normal[j] * factor);
    }
  }
  for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
    if (i % 3072 == 0) check_cancelled(stop);
    if (had_area[i / 3] && !has_area(mesh, i))
      invalid("glTF triangle collapsed at world position precision");
    if (mirrored) std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
  }
}

} // namespace cgpui::scene3d::gltf

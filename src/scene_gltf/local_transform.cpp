#include "nodes_internal.hpp"

#include <cmath>

namespace cgpui::scene3d::gltf {
namespace {

template<std::size_t N>
std::array<double, N> components(const Json& field) {
  const auto& values = field.array();
  if (values.size() != N) invalid("glTF transform has incorrect dimension");
  std::array<double, N> result;
  for (std::size_t i = 0; i < N; ++i) {
    result[i] = values[i].number();
    if (std::abs(result[i]) > 1e8) invalid("glTF transform component exceeds limit");
  }
  return result;
}

Transform::Basis rotation(const Json& field) {
  const auto& values = field.array();
  std::array<double, 4> q;
  if (values.size() != q.size()) invalid("glTF rotation requires four components");
  for (std::size_t i = 0; i < q.size(); ++i) q[i] = values[i].signed_unit_value();
  const auto [x, y, z, w] = q;
  const auto length2 = x*x + y*y + z*z + w*w;
  if (std::abs(length2 - 1) > 1e-5) invalid("glTF rotation requires a unit quaternion");
  const auto k = 2 / length2; // Normalize the small residual from decimal encoding.
  return {{{1 - k*(y*y + z*z), k*(x*y + w*z), k*(x*z - w*y)},
           {k*(x*y - w*z), 1 - k*(x*x + z*z), k*(y*z + w*x)},
           {k*(x*z + w*y), k*(y*z - w*x), 1 - k*(x*x + y*y)}}};
}

} // namespace

Transform local_transform(const Json& node) {
  const auto* translation = node.find("translation");
  const auto* quaternion = node.find("rotation");
  const auto* scale = node.find("scale");
  Transform local;
  if (const auto* matrix = node.find("matrix")) {
    if (translation || quaternion || scale) invalid("cannot combine glTF matrix and TRS");
    const auto m = components<16>(*matrix);
    if (m[3] != 0 || m[7] != 0 || m[11] != 0 || matrix->array()[15].index() != 1)
      invalid("expected affine glTF matrix");
    for (std::size_t i = 0; i < 3; ++i) local.axes[i] = {m[i*4], m[i*4 + 1], m[i*4 + 2]};
    local.origin = {m[12], m[13], m[14]};
    return local;
  }

  // T * R * S scales each rotation column, not each row or the translation.
  if (translation) local.origin = components<3>(*translation);
  if (quaternion) local.axes = rotation(*quaternion);
  if (scale) {
    const auto factors = components<3>(*scale);
    for (std::size_t i = 0; i < 3; ++i)
      for (double& component : local.axes[i]) component *= factors[i];
  }
  return local;
}

} // namespace cgpui::scene3d::gltf

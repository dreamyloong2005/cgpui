#include "geometry_internal.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <type_traits>

namespace cgpui::scene3d::gltf {
namespace {

// GLB is always little-endian. Read bytes, never alias unaligned binary as
// native floats or assume that the caller's span starts on a word boundary.
std::uint32_t little_endian(const std::uint8_t* data, std::uint32_t width) {
  std::uint32_t result = 0;
  for (std::uint32_t i = 0; i < width; ++i) result |= std::uint32_t(data[i]) << (8 * i);
  return result;
}

template<std::size_t N>
std::array<float, N> vector_at(const Accessor& accessor, std::uint32_t index) {
  const auto* data = accessor.data.data() + std::size_t(index) * accessor.stride;
  std::array<float, N> value;
  for (auto& element : value) {
    element = std::bit_cast<float>(little_endian(data, 4));
    if (!std::isfinite(element) || std::abs(element) > 1.0e8F) invalid("invalid mesh coordinate");
    data += 4;
  }
  return value;
}

template<class T, std::size_t N>
void verify_bound(const Json* field, const std::array<T, N>& actual) {
  if (!field) return;
  const auto& values = field->array();
  if (values.size() != N) invalid("accessor bound has incorrect dimension");
  for (std::size_t i = 0; i < N; ++i) {
    if constexpr (std::is_same_v<T, float>) {
      // glTF FLOAT min/max are compared at the accessor's precision.
      const auto n = values[i].number();
      if (!std::isfinite(n) || std::abs(n) > std::numeric_limits<float>::max() ||
          static_cast<float>(n) != actual[i])
        invalid("vector accessor bound does not match binary data");
    } else if (values[i].index() != actual[i]) {
      invalid("index accessor bound does not match binary data");
    }
  }
}

template<class T, std::size_t N>
struct Bounds {
  std::array<T, N> low{}, high{};

  void add(const std::array<T, N>& value, bool first) {
    for (std::size_t i = 0; i < N; ++i) {
      low[i] = first ? value[i] : std::min(low[i], value[i]);
      high[i] = first ? value[i] : std::max(high[i], value[i]);
    }
  }
  void verify(const Accessor& accessor) const {
    verify_bound(accessor.minimum, low);
    verify_bound(accessor.maximum, high);
  }
};

} // namespace

void append_vertices(Mesh& mesh, const Accessor& positions, const Accessor& normals,
                     const Accessor* uv, const std::array<float, 3>& color, std::uint32_t texture,
                     const std::stop_token& stop) {
  Bounds<float, 3> position_bounds, normal_bounds;
  Bounds<float, 2> uv_bounds;
  for (std::uint32_t i = 0; i < positions.count; ++i) {
    if (i % 1024 == 0) check_cancelled(stop);
    const auto point = vector_at<3>(positions, i);
    const auto normal = vector_at<3>(normals, i);
    const auto [x, y, z] = normal;
    if (std::abs(x * x + y * y + z * z - 1) > 0.005F) invalid("expected unit normals");
    position_bounds.add(point, i == 0);
    normal_bounds.add(normal, i == 0);
    SceneVertex vertex{point, normal, color};
    if (uv) {
      vertex.uv = vector_at<2>(*uv, i);
      for (float component : vertex.uv)
        if (component < 0 || component > 1) invalid("texture coordinate outside [0,1]");
      vertex.texture = texture;
      uv_bounds.add(vertex.uv, i == 0);
    }
    mesh.vertices.push_back(vertex);
  }
  position_bounds.verify(positions);
  normal_bounds.verify(normals);
  if (uv) uv_bounds.verify(*uv);
}

void append_indices(Mesh& mesh, const Accessor* indices, std::uint32_t base, std::uint32_t vertex_count,
                    const std::stop_token& stop) {
  if (!indices) {
    for (std::uint32_t i = 0; i < vertex_count; ++i) {
      if (i % 4096 == 0) check_cancelled(stop);
      mesh.indices.push_back(base + i);
    }
    return;
  }
  const auto width = indices->index_width;
  const auto restart = (std::uint64_t{1} << (8 * width)) - 1;
  Bounds<std::uint32_t, 1> bounds;
  for (std::uint32_t i = 0; i < indices->count; ++i) {
    if (i % 4096 == 0) check_cancelled(stop);
    const auto local = little_endian(indices->data.data() + std::size_t(i) * width, width);
    if (local == restart || local >= vertex_count) invalid("triangle index outside primitive or reserved");
    bounds.add({local}, i == 0);
    mesh.indices.push_back(base + local);
  }
  bounds.verify(*indices);
}

} // namespace cgpui::scene3d::gltf

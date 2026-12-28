#include "viewer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace lab::model {
namespace {

// An indexed primitive may refer to only a subset of a shared accessor.
// Compact the preview copy in vertex order, preserving triangle order.
bool compact(cgpui::scene3d::Mesh& mesh) {
  if (mesh.indices.empty() || mesh.vertices.size() > std::numeric_limits<std::uint32_t>::max()) return false;
  std::vector<std::uint32_t> remap(mesh.vertices.size());
  for (const auto index : mesh.indices) {
    if (index >= remap.size()) return false;
    remap[index] = 1;
  }
  std::uint32_t count = 0;
  for (std::size_t i = 0; i < remap.size(); ++i) {
    if (!remap[i]) continue;
    if (i != count) mesh.vertices[count] = mesh.vertices[i];
    remap[i] = count++;
  }
  for (auto& index : mesh.indices) index = remap[index];
  mesh.vertices.resize(count);
  return true;
}

} // namespace

LoadResult prepare_preview(Meshes meshes, std::stop_token stop) {
  const auto fail = [] {
    return std::unexpected(cgpui::Error{cgpui::ErrorCode::invalid_argument, "Cannot frame model"});
  };
  if (meshes.empty()) return fail();
  for (auto& mesh : meshes) if (stop.stop_requested() || !compact(mesh)) return fail();
  auto low = meshes.front().vertices.front().position, high = low;
  for (const auto& mesh : meshes) {
    if (stop.stop_requested()) return fail();
    for (const auto& vertex : mesh.vertices) {
      for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(vertex.position[i])) return fail();
        low[i] = std::min(low[i], vertex.position[i]);
        high[i] = std::max(high[i], vertex.position[i]);
      }
    }
  }
  // Frame only the local preview copy. The loader returns the original
  // coordinates, and the uniform scale preserves the supplied normals.
  double extent = 0;
  for (int i = 0; i < 3; ++i)
    extent = std::max(extent, double(high[i]) - low[i]);
  if (!(extent > 0)) return fail();
  for (auto& mesh : meshes) {
    if (stop.stop_requested()) return fail();
    for (auto& vertex : mesh.vertices) {
      for (int i = 0; i < 3; ++i) {
        const double center = (double(low[i]) + high[i]) / 2;
        vertex.position[i] = static_cast<float>((vertex.position[i] - center) * 2.2 / extent);
      }
    }
  }
  if (stop.stop_requested()) return fail();
  return Model::create(std::move(meshes), {.032F, .058F, .095F, 1});
}

bool Viewer::install(Model::Handle prepared) {
  if (!model.set_model(prepared)) return false;
  stats_ = std::to_string(prepared->mesh_count()) + " meshes    /    " +
           std::to_string(prepared->triangle_count()) + " triangles";
  return true;
}

bool Viewer::prepare(Meshes meshes) {
  auto result = prepare_preview(std::move(meshes));
  if (!result || !install(std::move(*result))) return false;
  jobs_.cancel();
  failed_ = loading_ = false;
  status_.clear();
  return true;
}

} // namespace lab::model

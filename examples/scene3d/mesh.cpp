#include "scene.hpp"

#include <algorithm>
#include <cmath>

namespace lab::scene3d {
namespace {

using Vec = std::array<float, 3>;
using cgpui::scene3d::Mesh;
constexpr Vec blue{0.14F, 0.66F, 1.0F};
constexpr Vec orange{1.0F, 0.35F, 0.15F};

void quad(Mesh& mesh, Vec a, Vec b, Vec c, Vec d, Vec normal, Vec color) {
  const auto i = static_cast<std::uint32_t>(mesh.vertices.size());
  for (Vec position : {a, b, c, d}) mesh.vertices.push_back({position, normal, color});
  mesh.indices.insert(mesh.indices.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
}

} // namespace

std::vector<Mesh> intersection(bool reverse) {
  std::vector<Mesh> meshes{{1}, {2}};
  constexpr float s = 0.65F;
  auto& box = meshes.front();
  quad(box, {-s,-s,s}, {s,-s,s}, {s,s,s}, {-s,s,s}, {0,0,1}, blue);
  quad(box, {s,-s,-s}, {-s,-s,-s}, {-s,s,-s}, {s,s,-s}, {0,0,-1}, blue);
  quad(box, {s,-s,s}, {s,-s,-s}, {s,s,-s}, {s,s,s}, {1,0,0}, blue);
  quad(box, {-s,-s,-s}, {-s,-s,s}, {-s,s,s}, {-s,s,-s}, {-1,0,0}, blue);
  quad(box, {-s,s,s}, {s,s,s}, {s,s,-s}, {-s,s,-s}, {0,1,0}, blue);
  quad(box, {-s,-s,-s}, {s,-s,-s}, {s,-s,s}, {-s,-s,s}, {0,-1,0}, blue);

  // z = s + slope*x: the orange panel is behind the left half of the
  // blue face and in front of its right half. Sorting objects cannot fix it.
  constexpr float w = 1.28F, h = .24F, slope = .68F;
  constexpr float far_z = s - w * slope, near_z = s + w * slope;
  const auto nz = 1.0F / std::sqrt(1 + slope * slope);
  quad(meshes.back(), {-w,-h,far_z}, {w,-h,near_z}, {w,h,near_z}, {-w,h,far_z},
       {-slope * nz, 0, nz}, orange);
  if (reverse) std::ranges::reverse(meshes);
  return meshes;
}

} // namespace lab::scene3d

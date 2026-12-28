#pragma once

#include "../../examples/scene_gltf/viewer.hpp"
#include "probe_image.hpp"

namespace lab::scene3d::probe {

struct PointCheck {
  unsigned id;
  float x, y;
};

// Values are relative to viewport height. Each patterned point lies inside
// a uniform patch, not on the antialiased boundary between two stripes.
inline constexpr PointCheck checks[]{{1, .12F, .14F}, {2, -.07F, -.09F}, {3, .12F, -.02F},
                                     {5, .03F, -.25F}, {2, -.088F, -.137F}, {2, -.07F, -.04F}};

inline bool same_boat(const lab::model::Meshes& a, const lab::model::Meshes& b, bool patterned) {
  if (a.size() != 5 || b.size() != a.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const auto& x = a[i];
    const auto& y = b[i];
    const unsigned maps = patterned && (i == 1 || i == 2) ? 1 : 0;
    if (x.textures.size() != maps || y.textures.size() != maps) return false;
    if (maps) {
      const auto& p = *x.textures.front();
      const auto& q = *y.textures.front();
      if (p.width != 128 || p.height != 128 || q.width != 128 || q.height != 128 || p.rgba != q.rgba)
        return false;
    }
    if (x.id != i + 1 || y.id != x.id || x.indices != y.indices ||
        x.vertices.size() != y.vertices.size()) return false;
    for (std::size_t j = 0; j < x.vertices.size(); ++j) {
      const auto& v = x.vertices[j];
      const auto& w = y.vertices[j];
      if (v.position != w.position || v.normal != w.normal || v.color != w.color) return false;
      if (v.uv != w.uv || v.texture != maps || w.texture != maps) return false;
    }
  }
  return true;
}

inline bool color(unsigned index, Pixel p, bool patterned) {
  const auto [r, g, b, a] = p;
  if (!a) return false;
  if (index == 4) return r > g + 25 && g > b + 60; // sun
  if (index == 5) return r > 165 && g > 165 && b > 150; // ivory stripe
  const auto id = checks[index].id;
  if (patterned && id == 2) return b > g + 60 && g > r + 25;
  if (patterned && id == 3) return g > b + 35 && b > r + 60;
  switch (id) {
    case 1: return g > r + 70 && b > r + 70;
    case 2: return r > 170 && g > 165 && b > 145 && r >= b;
    case 3: return r > g + 30 && g > b + 40;
    case 5: return r > g + 60 && r > b + 60;
    default: return false;
  }
}

} // namespace lab::scene3d::probe

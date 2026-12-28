#include "atlas_internal.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

namespace cgpui::detail {
namespace {
using Images = std::span<const SceneTexture::Handle>;
constexpr unsigned slots = 16, edge = 4096, max_pixels = 8 * 1024 * 1024;

struct Origin { unsigned x, y; };
struct Layout {
  unsigned width = 0, height = 0;
  std::array<Origin, slots> origins{};
};

// Test shelves along both axes without rotating texels. Only a sum of
// consecutive padded widths can change a shelf break. Reserve row 0 for
// plain triangles and extrude one texel on all sides for bilinear sampling.
void shelves(Images images, bool transpose, Layout& best) {
  const auto w = [&](unsigned i) { return (transpose ? images[i]->height : images[i]->width) + 2; };
  const auto h = [&](unsigned i) { return (transpose ? images[i]->width : images[i]->height) + 2; };
  std::array<unsigned, slots> order{};
  auto ids = std::span(order).first(images.size());
  std::iota(ids.begin(), ids.end(), 0u);
  std::ranges::sort(ids, [&](auto a, auto b) {
    return h(a) == h(b) ? a < b : h(a) > h(b);
  });
  const auto max_w = edge - unsigned(transpose);
  const auto max_h = edge - unsigned(!transpose);
  for (std::size_t start = 0; start < ids.size(); ++start) {
    unsigned capacity = 0;
    for (auto end : ids.subspan(start)) {
      capacity += w(end);
      if (capacity > max_w) break;
      Layout trial;
      unsigned x = 0, y = 0, used = 0, bottom = 0;
      for (auto i : ids) {
        if (w(i) > capacity) { bottom = max_h + 1; break; }
        if (x + w(i) > capacity) { y = bottom; x = 0; }
        if (!x) bottom = y + h(i);
        trial.origins[i] = transpose ? Origin{y + 1, x + 2} : Origin{x + 1, y + 2};
        x += w(i);
        used = std::max(used, x);
      }
      if (bottom > max_h) continue;
      trial.width = transpose ? bottom : used;
      trial.height = (transpose ? used : bottom) + 1;
      const unsigned area = trial.width * trial.height;
      if (area <= max_pixels && (!best.width || area < best.width * best.height)) best = trial;
    }
  }
}

void blit(const SceneTexture& src, Origin p, unsigned stride, std::vector<std::uint8_t>& dst) {
  for (unsigned y = 0; y < src.height + 2; ++y) {
    const auto row = std::clamp(y, 1u, src.height) - 1;
    const auto* input = src.rgba.data() + row * src.width * 4;
    auto* out = dst.data() + ((p.y - 1 + y) * stride + p.x - 1) * 4;
    std::copy_n(input, 4, out);
    std::copy_n(input, src.width * 4, out + 4);
    std::copy_n(input + (src.width - 1) * 4, 4, out + (src.width + 1) * 4);
  }
}

auto invalid(const char* message) {
  return std::unexpected(Error{ErrorCode::invalid_argument, message});
}
auto full() {
  return std::unexpected(Error{ErrorCode::asset_too_large, "scene texture atlas exceeds budget"});
}
} // namespace

Result<SceneTexture::Handle> SceneAtlas::pack(std::span<SceneVertex> vertices,
    std::span<const std::uint32_t> indices, Images textures) {
  if (textures.size() > slots) return full();
  unsigned remaining = 4 * 1024 * 1024;
  for (const auto& image : textures) {
    if (!image) return invalid("empty scene texture");
    if (image->width > 2048 || image->height > 2048 || image->width * image->height > remaining)
      return full();
    remaining -= image->width * image->height;
  }
  std::array<bool, slots + 1> used{};
  for (const auto& v : vertices) {
    if (v.texture > textures.size()) return invalid("missing scene texture");
    used[v.texture] = true;
  }
  if (textures.empty()) {
    static const SceneTexture::Handle white(new SceneTexture(1, 1, {255, 255, 255, 255}));
    return white;
  }
  for (std::size_t i = 0; i < indices.size(); i += 3) {
    const auto id = vertices[indices[i]].texture;
    if (vertices[indices[i + 1]].texture != id || vertices[indices[i + 2]].texture != id)
      return invalid("triangle corners must agree on one texture");
  }
  for (unsigned i = 1; i <= textures.size(); ++i)
    if (!used[i]) return invalid("unused scene texture");
  if (textures.size() == 1 && !used[0]) return textures.front();

  Layout layout;
  shelves(textures, false, layout);
  shelves(textures, true, layout);
  if (!layout.width) return full();
  const auto w = layout.width, h = layout.height;
  std::vector<std::uint8_t> data(w * h * 4, 255);
  for (std::size_t i = 0; i < textures.size(); ++i) blit(*textures[i], layout.origins[i], w, data);
  for (auto& v : vertices) {
    if (v.texture == 0) {
      v.uv = {.5F / w, .5F / h};
    } else {
      const auto& image = *textures[v.texture - 1];
      const auto [x, y] = layout.origins[v.texture - 1];
      v.uv = {(x + v.uv[0] * image.width) / w, (y + v.uv[1] * image.height) / h};
    }
  }
  return SceneTexture::Handle(new SceneTexture(w, h, std::move(data)));
}

} // namespace cgpui::detail

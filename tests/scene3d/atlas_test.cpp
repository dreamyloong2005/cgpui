#include "cgpui/scene3d/view.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <utility>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using Bytes = std::vector<std::uint8_t>;
using Texture = SceneTexture::Handle;
constexpr Color clear{0, 0, 0, 1};
constexpr ScenePass::Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

Mesh mesh(unsigned id, Texture img = {}) {
  Mesh m{id, {}, {0, 1, 2}};
  for (const auto uv : {std::array{0.f, 0.f}, std::array{1.f, 0.f}, std::array{0.f, 1.f}}) {
    m.vertices.push_back({{2 * uv[0] - 1, 1 - 2 * uv[1], 0}, {0, 0, 1}, {1, 1, 1}, uv, img ? 1u : 0u});
  }
  if (img) m.textures.push_back(std::move(img));
  return m;
}

bool valid_source() {
  CHECK(!SceneTexture::create(0, 0, {}) && !SceneTexture::create(1, 1, {1, 2, 3, 254}));
  CHECK(!SceneTexture::create(1, 2, {1, 2, 3, 255}) && !SceneTexture::create(1, 1, {1, 2, 3, 255, 0}));
  CHECK(!SceneTexture::create(2049, 1, Bytes(2049 * 4, 255)));
  Bytes bytes{0, 0, 255, 255};
  auto blue = SceneTexture::create(1, 1, bytes);
  CHECK(blue && (*blue)->rgba == bytes);
  bytes[0] = 44;
  CHECK(!(*blue)->rgba[0]);
  bytes.reserve(2048u * 2048 * 4 + 1);
  CHECK(!SceneTexture::create(1, 1, std::move(bytes)));
  const auto m = mesh(1, *blue);
  const auto plain = ScenePass::create(mesh(1).vertices, m.indices, identity, clear);
  CHECK(plain && !(*plain)->textured && (*plain)->atlas->rgba == Bytes(4, 255));
  CHECK(!ScenePass::create(m.vertices, m.indices, identity, clear));
  CHECK(!ScenePass::create(m.vertices, m.indices, identity, clear, {nullptr}));
  CHECK(!ScenePass::create(m.vertices, m.indices, identity, clear, {*blue, *blue}));
  auto mixed = m;
  mixed.vertices[1].texture = 0;
  CHECK(!ScenePass::create(mixed.vertices, mixed.indices, identity, clear, {*blue}));
  for (const auto uv : {-1.f, 1.0001f, std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
    mixed = m;
    mixed.vertices[0].uv[1] = uv;
    CHECK(!ScenePass::create(mixed.vertices, mixed.indices, identity, clear, {*blue}));
  }
  return true;
}

bool packed() {
  auto a = *SceneTexture::create(2, 1, {10, 0, 0, 255, 20, 0, 0, 255});
  auto b = *SceneTexture::create(1, 2, {30, 0, 0, 255, 40, 0, 0, 255});
  SceneView view({10});
  CHECK(view.set_meshes({mesh(1, a), mesh(2, a)}));
  CHECK(view.pass()->atlas == a); // No copy for one shared image.
  std::weak_ptr<const SceneTexture> original = a;
  CHECK(view.set_meshes({mesh(1, a), mesh(2, b), mesh(3), mesh(4, a)}));
  auto pass = view.pass();
  CHECK(pass && pass->textured && pass->atlas != a && pass->atlas != b);
  a.reset();
  CHECK(original.expired());
  const auto& image = *pass->atlas;
  CHECK(pass->vertices[9].uv == pass->vertices[0].uv);
  CHECK(pass->vertices[3].texture == 2 && pass->vertices[6].texture == 0);
  // Each UV corner lies on the boundary between a texel and its guard.
  // All four taps must read that texel, even when another material abuts it.
  for (int i = 0; i < 6; ++i) {
    const auto [u, v] = pass->vertices[i].uv;
    const int x = int(std::lround(u * image.width)), y = int(std::lround(v * image.height));
    CHECK(x >= 1 && y >= 1 && x < int(image.width) && y < int(image.height));
    for (auto row : {y - 1, y}) for (auto col : {x - 1, x})
      CHECK(image.rgba[4 * (row * image.width + col)] == std::array{10,20,10,30,30,40}[i]);
  }
  CHECK(image.rgba[0] == 255 && pass->vertices[6].uv[1] == .5f / image.height);
  CHECK(view.set_camera({.yaw = .2f}) && view.pass() != pass && view.pass()->atlas == pass->atlas);
  CHECK(!view.pass()->texture_uploads());
  auto current = view.pass();
  auto bad = mesh(1, b);
  bad.vertices[0].texture = 2;
  CHECK(!view.set_meshes({bad, mesh(2, b)}) && view.pass() == current);
  std::weak_ptr<const SceneTexture> retired = pass->atlas;
  pass.reset();
  CHECK(view.set_meshes({mesh(1)}) && !retired.expired()); // still held by current
  current.reset();
  CHECK(retired.expired());
  return true;
}

bool budget() {
  SceneView view({8});
  std::vector<Mesh> batch;
  for (unsigned i = 1; i <= 16; ++i)
    batch.push_back(mesh(i, *SceneTexture::create(i, 1, Bytes(i * 4, 255))));
  CHECK(view.set_meshes(batch));
  batch.push_back(mesh(17, *SceneTexture::create(1, 1, Bytes(4, 255))));
  CHECK(!view.set_meshes(batch));
  const auto one = *SceneTexture::create(2048, 2048, Bytes(2048 * 2048 * 4, 255));
  CHECK(view.set_meshes({mesh(1, one), mesh(2, one)}));
  CHECK(!view.set_meshes({mesh(1, one), batch.back()}) && view.pass()->atlas == one);
  return true;
}
} // namespace

int main() { return valid_source() && packed() && budget() ? 0 : 1; }

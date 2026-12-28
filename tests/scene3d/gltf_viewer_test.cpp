#include "../../examples/scene_gltf/viewer.hpp"
#include "cgpui/scene3d/gltf.hpp"
#include "fixture.hpp"

#include <iostream>

namespace {
using namespace gltf_fixture;
using cgpui::scene3d::load_gltf;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool framing() {
  // The first and last vertices are unused. Their bounds are valid for
  // POSITION but should have no effect on the framing of the triangle.
  auto json = changed(document(), R"("byteLength":78)", R"("byteLength":126)");
  json = changed(json, R"("byteLength":72)", R"("byteLength":120)");
  json = changed(json, R"("byteOffset":72)", R"("byteOffset":120)");
  for (int i = 0; i < 2; ++i) json = changed(json, R"("count":3)", R"("count":5)");
  json = changed(json, "[-1,-1,0]", "[-100000000,-1,0]");
  json = changed(json, "[1,1,0]", "[100000000,1,0]");
  Bytes bytes;
  for (const auto x : {-1e8f, 1e8f}) {
    for (const auto v : {x, 0.f, 0.f, 0.f, 0.f, 1.f}) append(bytes, std::bit_cast<std::uint32_t>(v));
    if (x < 0) {
      const auto triangle = binary(0);
      bytes.insert(bytes.end(), triangle.begin(), triangle.end());
    }
  }
  for (const auto i : {3, 1, 2}) append(bytes, i, 2);

  auto source = load_gltf(json, "mesh.bin", bytes);
  CHECK(source && source->front().vertices.size() == 5);
  lab::model::Viewer viewer;
  CHECK(viewer.prepare(*source));
  CHECK(viewer.model.layout({{0, 0}, {200, 200}}));
  CHECK(viewer.model.pick({100, 140}) == 1);
  const auto pass = viewer.model.pass();
  CHECK(pass && pass->vertices.size() == 3);
  CHECK(pass->indices == std::vector<std::uint32_t>{2, 0, 1});
  CHECK(pass->vertices[0].position[0] == -1.1f && pass->vertices[1].position[0] == 1.1f);
  source->front().indices.back() = 5;
  CHECK(!viewer.prepare(*source) && viewer.model.pass() == pass);
  return true;
}
} // namespace

int main() { return framing() ? 0 : 1; }

#include "cgpui/scene3d/gltf.hpp"
#include "cgpui/scene3d/view.hpp"
#include "gltf_texture_fixture.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <utility>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using namespace gltf_fixture;
using Vec = std::array<float, 3>;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

std::string nodes(std::string_view list, std::string_view roots = "0") {
  auto json = changed(document(), R"("nodes":[0])", R"("nodes":[)" + std::string(roots) + "]");
  return changed(json, R"({"mesh":0})", list);
}

bool near_vector(Vec actual, Vec expected) {
  for (unsigned i = 0; i < 3; ++i) if (!(std::abs(actual[i] - expected[i]) < 1.e-5f)) return false;
  return true;
}

bool transformed_texture() {
  auto [json, bytes] = textured({corners(), corners()});
  json = changed(json, R"({"mesh":0})", R"(
    {"name":"parent","children":[1],"translation":[1,2,3],"scale":[-2,3,4],
      "rotation":[0,0,0.70710678,0.70710678]},
    {"mesh":0,"matrix":[0,0,-1,0, 0,1,0,0, 1,0,0,0, 3,4,5,1]})");
  for (unsigned offset : {12u, 36u, 60u}) {
    put(bytes, offset, std::bit_cast<std::uint32_t>(.6f));
    put(bytes, offset + 8, std::bit_cast<std::uint32_t>(.8f));
  }
  // Local +90 Y, then parent T * Rz(+90) * S. World position becomes
  // (-3y-11,-2z-4,-4x+23); the normal is proportional to (0,-8,-3).
  const Vec positions[] = {{-8,-4,27}, {-8,-4,19}, {-14,-4,23}};
  const std::array<float, 2> uv[] = {{0,1}, {1,1}, {.5f,0}};
  const auto external = load_gltf(json, "mesh.bin", bytes);
  const auto packed = load_glb(glb(changed(json, R"("uri":"mesh.bin",)", ""), bytes));
  for (const auto* result : {&external, &packed}) {
    if (!*result) std::cerr << result->error().message << '\n';
    CHECK(*result && (*result)->size() == 1);
    const auto& mesh = (*result)->front();
    CHECK(mesh.id == 1 && mesh.vertices.size() == 6 && mesh.textures.size() == 2);
    CHECK(mesh.indices == std::vector<std::uint32_t>{0,2,1, 3,5,4});
    for (unsigned i = 0; i < 6; ++i) {
      const auto& v = mesh.vertices[i];
      CHECK(near_vector(v.position, positions[i % 3]));
      CHECK(near_vector(v.normal, {0,-8/std::sqrt(73.f),-3/std::sqrt(73.f)}));
      CHECK(v.uv == uv[i % 3] && v.texture == 1 + i / 3 && v.color == Vec{1,.5f,.25f});
    }
  }
  return true;
}

bool picking() {
  // Mesh 1 is both a parent and an object. The two reflections cancel
  // only for mesh 0. Both meshes read the same local position accessor.
  auto json = nodes(R"({"mesh":0,"translation":[-3,0,0],"scale":[-1,1,1]},
    {"mesh":1,"children":[0],"translation":[-0.75,0,0],"scale":[-0.5,0.5,1]})", "1");
  const auto begin = json.find(R"({"primitives":[)");
  const auto mesh = json.substr(begin, json.size() - begin - 2);
  json = changed(json, mesh, mesh + "," + mesh);
  auto loaded = load_gltf(json, "mesh.bin", binary());
  CHECK(loaded && loaded->size() == 2);
  CHECK(loaded->front().id == 1 && loaded->front().indices == std::vector<std::uint32_t>{2,0,1});
  CHECK(loaded->back().id == 2 && loaded->back().indices == std::vector<std::uint32_t>{2,1,0});
  SceneView view({11});
  CHECK(view.set_meshes(std::move(*loaded)) && view.layout({{0,0}, {200,200}}));
  CHECK(view.pick({55,100}) == 2 && !view.pick({100,100}) && view.pick({145,100}) == 1);
  CHECK(!load_gltf(changed(json, R"("mesh":0,)", ""), "mesh.bin", binary())); // Orphan mesh.
  return true;
}

bool local_bounds() {
  // Individually decomposable TRS nodes can compose to a world shear.
  const auto json = nodes(R"({"children":[1],"scale":[2,1,1]},
    {"mesh":0,"rotation":[0,0,0.38268343,0.92387953]})");
  auto bytes = binary();
  put(bytes, 12, std::bit_cast<std::uint32_t>(1.f));
  put(bytes, 20, 0);
  const auto loaded = load_gltf(json, "mesh.bin", bytes);
  CHECK(loaded && loaded->size() == 1 && loaded->front().vertices.size() == 3);
  const auto& first = loaded->front().vertices.front();
  CHECK(near_vector(first.position, {0,-std::sqrt(2.f),0}));
  CHECK(near_vector(first.normal, {1/std::sqrt(5.f),2/std::sqrt(5.f),0}));
  CHECK(!load_gltf(changed(json, "[-1,-1,0]", "[-2,-1,0]"), "mesh.bin", bytes));
  put(bytes, 12, std::bit_cast<std::uint32_t>(2.f)); // Must not silently normalize a bad source.
  CHECK(!load_gltf(json, "mesh.bin", bytes));
  return true;
}

bool rejected() {
  const auto bad = [](std::string_view list, std::string_view roots = "0") {
    const auto result = load_gltf(nodes(list, roots), "mesh.bin", binary());
    if (result) std::cerr << "accepted " << list << " roots=" << roots << '\n';
    return !result && result.error().code == ErrorCode::invalid_argument;
  };
  CHECK(bad(R"({"mesh":0})", "0,0"));
  CHECK(bad(R"({"children":[1]},{"mesh":0})", "0,1"));
  CHECK(bad(R"({"mesh":0},{"mesh":0})", "0,1"));
  CHECK(bad(R"({"mesh":0},{})"));
  CHECK(bad(R"({"mesh":0,"children":[0]})"));
  CHECK(bad(R"({"children":[1]},{"mesh":0,"children":[0]})"));
  CHECK(bad(R"({"children":[1,2]},{"children":[3]},{"children":[3]},{"mesh":0})"));
  CHECK(bad(R"({"children":[1,1]},{"mesh":0})"));
  CHECK(bad(R"({"children":[2]},{"mesh":0})"));
  CHECK(bad(R"({"children":[1],"scale":[100000,1,1]},{"mesh":0,"scale":[100000,1,1]})"));
  CHECK(bad(R"({"children":[1],"scale":[1e-24,1,1]},{"mesh":0,"scale":[1e-24,1,1]})"));
  // The quaternion range applies to the decimal token, not its rounded double.
  CHECK(bad(R"({"mesh":0,"rotation":[0,0,0,1.000000000000000001]})"));
  CHECK(bad(R"({"mesh":0,"rotation":[-10000000000000001e-16,0,0,0]})"));
  CHECK(load_gltf(nodes(R"({"mesh":0,"rotation":[0,0,0,-0.99999999999999999]})"), "mesh.bin", binary()));
  for (const auto* field : {
      R"("children":[])", R"("children":[0.5])", R"("skin":0)", R"("translation":[0,null,0])",
      R"("scale":[1,0,1])", R"("scale":[1,1])", R"("rotation":[0,0,1])", R"("rotation":[0,0,0,0])",
      R"("rotation":[1,1,0,0])", R"("matrix":[1,0,0,1])", R"("translation":[100000000,0,0])",
      R"("matrix":[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1],"scale":[1,1,1])",
      R"("matrix":[1,0,0,1, 0,1,0,0, 0,0,1,0, 0,0,0,1])", // Perspective
      R"("matrix":[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,0.9999999999999999999])",
      R"("matrix":[1,0,0,0, 0,1,0,0, 0,0,0,0, 0,0,0,1])", // Singular
      R"("matrix":[1,0,0,0, 1,1,0,0, 0,0,1,0, 0,0,0,1])"}) // Local shear
    CHECK(bad(std::string(R"({"mesh":0,)") + field + "}"));
  return true;
}

bool budgets() {
  // Index chains are flat JSON; they must have their own traversal bound.
  const auto chain = [](unsigned size) {
    std::string list;
    for (unsigned i = 1; i < size; ++i) list += R"({"children":[)" + std::to_string(i) + "]},";
    return nodes(list + R"({"mesh":0})");
  };
  const auto broad = [](unsigned size) {
    std::string siblings, children;
    for (unsigned i = 1; i < size; ++i) {
      siblings += ",{}";
      if (i > 1) children += ',';
      children += std::to_string(i);
    }
    return nodes(R"({"mesh":0,"children":[)" + children + "]}" + siblings);
  };
  const auto over = [](const std::string& json) {
    const auto loaded = load_gltf(json, "mesh.bin", binary());
    return !loaded && loaded.error().code == ErrorCode::asset_too_large;
  };
  CHECK(load_gltf(chain(64), "mesh.bin", binary()) && over(chain(65)));
  CHECK(load_gltf(broad(4096), "mesh.bin", binary()) && over(broad(4097)));
  return true;
}
} // namespace

int main() { return transformed_texture() && picking() && local_bounds() && rejected() && budgets() ? 0 : 1; }

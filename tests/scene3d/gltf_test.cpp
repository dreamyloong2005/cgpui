#include "cgpui/scene3d/gltf.hpp"
#include "cgpui/scene3d/view.hpp"
#include "fixture.hpp"

#include <array>
#include <iostream>
#include <span>
#include <utility>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using namespace gltf_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool visible(Result<std::vector<Mesh>> meshes, unsigned width) {
  if (!meshes) std::cerr << "index bytes=" << width << ": " << meshes.error().message << '\n';
  CHECK(meshes && meshes->size() == 1);
  const auto& mesh = meshes->front();
  CHECK(mesh.id == 1 && mesh.vertices.size() == 3);
  const std::vector<std::uint32_t> expected = width ? std::vector<std::uint32_t>{2, 0, 1}
                                                  : std::vector<std::uint32_t>{0, 1, 2};
  CHECK(mesh.indices == expected && mesh.vertices[0].position[0] == -1 && mesh.vertices[2].position[1] == 1);
  for (const auto& v : mesh.vertices) {
    CHECK(v.normal == std::array{0.f, 0.f, 1.f});
    CHECK(v.color == std::array{.25f, .5f, 1.f});
  }
  SceneView view({9});
  CHECK(view.set_meshes(std::move(*meshes)) && view.layout({{20, 30}, {240, 160}}));
  CHECK(view.pick({140, 110}) == 1 && !view.pick({22, 31}));
  return true;
}

bool accepted() {
  for (const unsigned width : {0u, 1u, 2u, 4u}) {
    CHECK(visible(load_gltf(document(width), "mesh.bin", binary(width)), width));
    CHECK(visible(load_glb(glb(document(width, false), binary(width))), width));
  }
  auto plain = changed(document(), R"(,"material":0)", "");
  plain.erase(plain.find(R"("materials":)"), plain.find(R"("meshes":)") - plain.find(R"("materials":)"));
  CHECK(load_gltf(plain, "mesh.bin", binary()));
  const auto near_white = changed(document(), "0.25,0.5,1,1", "0.99999999999999999,0.5,1,1");
  const auto colored = load_gltf(near_white, "mesh.bin", binary());
  CHECK(colored && colored->front().vertices.front().color[0] == 1.f);
  // Two primitives, one mesh. The second local index stream needs rebasing.
  auto repeated = changed(document(), R"("mode":4})",
      R"("mode":4},{"attributes":{"POSITION":0,"NORMAL":1},"indices":2,"material":0})");
  auto joined = load_gltf(repeated, "mesh.bin", binary());
  CHECK(joined && joined->size() == 1 && joined->front().vertices.size() == 6);
  CHECK(joined->front().indices == std::vector<std::uint32_t>{2, 0, 1, 5, 3, 4});
  // Deinterleaved FLOAT accessors with no explicit byteStride.
  auto split = changed(document(0, false), R"("byteLength":72,"byteStride":24)",
      R"("byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36)");
  split = changed(split, R"("bufferView":0,"byteOffset":12)", R"("bufferView":1)");
  const auto bytes = binary(0);
  Bytes planar;
  for (unsigned component : {0u, 12u}) for (unsigned vertex : {0u, 24u, 48u}) {
    const auto first = bytes.begin() + component + vertex;
    planar.insert(planar.end(), first, first + 12);
  }
  CHECK(visible(load_glb(glb(split, planar)), 0));
  return true;
}

bool container() {
  const auto valid = glb(document(2, false), binary());
  const auto length = static_cast<std::uint32_t>(valid.size());
  const auto bin_header = length - 8 - 80; // 78 bytes plus two padding bytes.
  for (std::size_t cut = 0; cut < length; ++cut) {
    if (load_glb(std::span{valid}.first(cut))) {
      std::cerr << "accepted truncated GLB of " << cut << " bytes\n";
      return false;
    }
  }
  const std::pair<unsigned, unsigned> corrupt[] = {{0u, 0u}, {4u, 1u}, {8u, length + 1}, {12u, 0xfffffffcu},
           {12u, bin_header - 21}, {16u, 0x004e4942u}, {bin_header, 76u}, {bin_header, 84u},
           {bin_header + 4, 0x4e4f534au}};
  for (const auto& [offset, word] : corrupt) {
    auto bad = valid;
    put(bad, offset, word);
    if (load_glb(bad)) {
      std::cerr << "accepted corrupted GLB word " << word << " at " << offset << '\n';
      return false;
    }
  }
  auto bad = valid;
  bad.back() = 1;
  CHECK(!load_glb(bad));
  bad = valid;
  append(bad, 4);
  append(bad, 0x004e4942);
  append(bad, 0);
  put(bad, 8, length + 12);
  CHECK(!load_glb(bad));
  CHECK(!load_glb(glb(document(), binary()))); // External URI inside GLB.
  return true;
}

bool schema() {
  const auto json = document();
  const auto bytes = binary();
  const auto invalid = [&](std::string_view from, std::string_view to) {
    return !load_gltf(changed(json, from, to), "mesh.bin", bytes);
  };
  CHECK(invalid("2.0", "1.0") && invalid(R"("scene":0)", R"("scene":1)"));
  CHECK(invalid(R"("nodes":[0])", R"("nodes":[1])") && invalid(R"("mesh":0)", R"("mesh":9)"));
  CHECK(invalid(R"("mesh":0)", R"("mesh":0,"translation":[1,0])"));
  CHECK(invalid(R"("asset":)", R"("extensionsUsed":["KHR_mesh_quantization"],"asset":)"));
  CHECK(invalid(R"("asset":)", R"("animations":[{}],"asset":)"));
  CHECK(invalid(R"("asset":)", R"("extensions":{"custom":{}},"asset":)"));
  CHECK(invalid(R"("mode":4)", R"("mode":5)") && invalid(R"("indices":2)", R"("indices":0)"));
  CHECK(invalid(R"("material":0)", R"("material":1)") && invalid("0.25,0.5,1,1", "0.25,0.5,1,0.5"));
  CHECK(invalid("0.25,0.5,1,1", "0.25,2,1,1"));
  CHECK(invalid("0.25,0.5,1,1", "1.00000000000000001,0.5,1,1"));
  CHECK(invalid("0.25,0.5,1,1", "0.25,0.5,1,0.99999999999999999"));
  CHECK(invalid(R"("NORMAL":1)", R"("NORMAL":0.99999999999999999)"));
  CHECK(invalid(R"("baseColorFactor":)", R"("baseColorTexture":{"index":0},"baseColorFactor":)"));
  CHECK(invalid(R"(,"NORMAL":1)", "") && invalid(R"("POSITION":0)", R"("POSITION":3)"));
  CHECK(invalid(R"("NORMAL":1)", R"("NORMAL":1,"TEXCOORD_0":1)"));
  CHECK(invalid(R"("bufferView":0)", R"("bufferView":0,"sparse":{"count":1})"));
  CHECK(invalid(R"("bufferView":0)", R"("bufferView":2)") && invalid(R"("buffer":0)", R"("buffer":1)"));
  CHECK(invalid(R"("count":3)", R"("count":4294967295)") && invalid("5126", "5123"));
  CHECK(invalid(R"("byteOffset":12)", R"("byteOffset":13)") && invalid("5123", "5122"));
  CHECK(invalid(R"("byteLength":72)", R"("byteLength":71)") && invalid("SCALAR", "VEC3"));
  CHECK(invalid(R"("byteStride":24)", R"("byteStride":10)"));
  CHECK(invalid(R"(,"min":[-1,-1,0])", "") && invalid(R"(,"max":[1,1,0])", ""));
  CHECK(invalid("[-1,-1,0]", "[-2,-1,0]") && invalid("[1,1,0]", "[0.5,1,0]"));
  CHECK(!load_gltf(json + "!", "mesh.bin", bytes) && !load_gltf(json.substr(1), "mesh.bin", bytes));
  return true;
}

bool payload() {
  const auto json = document();
  const auto bytes = binary();
  CHECK(!load_gltf(document(2, false), "mesh.bin", bytes));
  CHECK(!load_gltf(json, "other.bin", bytes));
  for (const auto* uri : {"", "../mesh.bin", "/mesh.bin", "a/b.bin", "a\\\\b.bin", "data:,123", "file:mesh.bin"}) {
    const auto name = std::string_view(uri) == "a\\\\b.bin" ? "a\\b.bin" : uri;
    CHECK(!load_gltf(changed(json, "mesh.bin", uri), name, bytes));
  }
  CHECK(!load_gltf(json, "mesh.bin", std::span{bytes}.first(77)));
  auto bad = bytes;
  bad[72] = 3;
  CHECK(!load_gltf(json, "mesh.bin", bad));
  const std::pair<unsigned, unsigned> invalid[] = {{0, 0x7fc00000u}, {32, 0x7f800000u}, {20, 0}, {44, 0xff800000u}};
  for (const auto& [offset, bits] : invalid) {
    bad = bytes;
    put(bad, offset, bits);
    CHECK(!load_glb(glb(document(2, false), bad)));
  }
  auto large = json;
  large.resize(2 * 1024 * 1024 + 1, ' ');
  CHECK(!load_gltf(large, "mesh.bin", bytes));
  bad = bytes;
  bad.resize(16 * 1024 * 1024 + 1);
  CHECK(!load_gltf(changed(json, "78", std::to_string(bad.size())), "mesh.bin", bad));
  return true;
}
} // namespace

int main() {
  return accepted() && container() && schema() && payload() ? 0 : 1;
}

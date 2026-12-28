#include "cgpui/scene3d/gltf.hpp"
#include "gltf_texture_fixture.hpp"

#include <array>
#include <iostream>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using namespace gltf_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

auto read(const Fixture& file) { return load_gltf(file.json, "mesh.bin", file.bytes); }

bool triangle(const Result<std::vector<Mesh>>& loaded) {
  if (!loaded) std::cerr << loaded.error().message << '\n';
  CHECK(loaded && loaded->size() == 1);
  const auto& mesh = loaded->front();
  CHECK(mesh.textures.size() == 1 && mesh.vertices.size() == 3);
  const auto& source = mesh.textures[0];
  CHECK(source && source->width == 2 && source->height == 2);
  CHECK(source->rgba == Bytes{255,0,0,255, 0,255,0,255, 0,0,255,255, 255,255,255,255});
  CHECK(mesh.vertices[0].uv == std::array{0.f, 1.f});
  CHECK(mesh.vertices[1].uv == std::array{1.f, 1.f});
  CHECK(mesh.vertices[2].uv == std::array{.5f, 0.f});
  for (const auto& vertex : mesh.vertices)
    CHECK(vertex.texture == 1 && vertex.color == std::array{1.f, .5f, .25f});
  return true;
}

bool accepted() {
  auto [json, bytes] = textured({corners()});
  CHECK(triangle(load_gltf(json, "mesh.bin", bytes)));
  const auto embedded = changed(json, R"("uri":"mesh.bin",)", "");
  CHECK(triangle(load_glb(glb(embedded, bytes))));
  auto plain = changed(json, R"("baseColorFactor":[1,0.5,0.25,1],)", "");
  plain = changed(plain, R"("index":0)", R"("index":0,"texCoord":0)");
  const auto white = load_gltf(plain, "mesh.bin", bytes);
  CHECK(white && white->front().vertices[0].color == std::array{1.f, 1.f, 1.f});

  // Interleaved UV is relative to each complete position/normal pair.
  auto interleaved = changed(json, R"("byteLength":72,"byteStride":24)", R"("byteLength":96,"byteStride":32)");
  interleaved = changed(interleaved, R"({"buffer":0,"byteOffset":72,"byteLength":24},)", "");
  interleaved = changed(interleaved, R"("bufferView":1)", R"("bufferView":0,"byteOffset":24)");
  interleaved = changed(interleaved, R"("bufferView":2)", R"("bufferView":1)");
  Bytes packed;
  for (int i = 0; i < 3; ++i) {
    const auto vertex = bytes.begin() + i * 24;
    const auto uv = bytes.begin() + 72 + i * 8;
    packed.insert(packed.end(), vertex, vertex + 24);
    packed.insert(packed.end(), uv, uv + 8);
  }
  packed.insert(packed.end(), bytes.begin() + 96, bytes.end());
  CHECK(triangle(load_gltf(interleaved, "mesh.bin", packed)));
  return true;
}

bool material_slots() {
  auto [json, bytes] = textured({corners()});
  const auto begin = json.find(R"({"primitives":[)");
  const auto mesh = json.substr(begin, json.size() - begin - 2);
  auto aliases = changed(json, R"("nodes":[0])", R"("nodes":[0,1])");
  aliases = changed(aliases, R"({"mesh":0})", R"({"mesh":0},{"mesh":1})");
  aliases = changed(aliases, mesh, mesh + "," + mesh);
  const auto shared = load_gltf(aliases, "mesh.bin", bytes);
  CHECK(shared && shared->size() == 2 && shared->front().textures.size() == 1);
  CHECK(shared->front().textures == shared->back().textures);

  const auto mixed = changed(json, R"("material":0})",
      R"("material":0},{"attributes":{"POSITION":0,"NORMAL":1}},)"
      R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"material":0})");
  const auto result = load_gltf(mixed, "mesh.bin", bytes);
  CHECK(result && result->front().vertices.size() == 9 && result->front().textures.size() == 1);
  const auto& vertices = result->front().vertices;
  CHECK(vertices[0].texture == 1 && vertices[3].texture == 0 && vertices[6].texture == 1);
  CHECK(vertices[3].color == std::array{1.f, 1.f, 1.f});
  auto pair = textured({corners(), corners()});
  const auto distinct = read(pair);
  CHECK(distinct && distinct->front().textures.size() == 2 && distinct->front().vertices[3].texture == 2);
  return true;
}

bool rejected() {
  auto [json, bytes] = textured({corners()});
  const auto bad = [&](std::string_view from, std::string_view to) {
    return !load_gltf(changed(json, from, to), "mesh.bin", bytes);
  };
  CHECK(bad(R"("source":0)", R"("source":1)") && bad(R"("sampler":0)", R"("sampler":3)"));
  CHECK(bad(R"("index":0)", R"("index":1)") && bad(R"("index":0)", R"("index":0,"texCoord":1)"));
  CHECK(bad("image/png", "image/jpeg") && bad(R"("mimeType":)", R"("uri":"file.png","mimeType":)"));
  CHECK(bad("9729", "9728") && bad("33071", "10497") && bad(R"("wrapS":33071,)", ""));
  CHECK(bad(R"("bufferView":2)", R"("bufferView":0)") && bad(R"("bufferView":2)", R"("bufferView":3)"));
  CHECK(bad(R"("byteOffset":96)", R"("target":34962,"byteOffset":96)"));
  CHECK(bad(R"("byteOffset":96)", R"("byteStride":4,"byteOffset":96)"));
  CHECK(bad(R"("byteOffset":96)", R"("byteOffset":95)"));
  CHECK(bad(R"("byteLength":24)", R"("byteLength":25)")); // UV view overlaps intact PNG.
  CHECK(bad(R"("TEXCOORD_0":2)", R"("TEXCOORD_0":1)") && bad(R"(,"TEXCOORD_0":2)", ""));
  CHECK(bad(R"("bufferView":1,"count":3)", R"("bufferView":1,"count":2)"));
  CHECK(bad(R"("POSITION":0)", R"("POSITION":2)") && bad("VEC2", "VEC3"));
  CHECK(bad(R"("max":[1,1])", R"("max":[1,0.5])") && bad(R"("byteLength":24)", R"("byteLength":23)"));
  const auto no_bounds = changed(json, R"(,"min":[0,0],"max":[1,1])", "");
  CHECK(triangle(load_gltf(no_bounds, "mesh.bin", bytes)));
  for (auto bits : {0x7fc00000u, 0x7f800000u, 0xbf000000u, 0x40000000u}) {
    auto corrupt = bytes;
    put(corrupt, 88, bits);
    CHECK(!load_gltf(no_bounds, "mesh.bin", corrupt));
  }
  bytes.pop_back();
  const auto cut = changed(changed(json, "171", "170"), "75", "74");
  CHECK(!load_gltf(cut, "mesh.bin", bytes));
  CHECK(!read(textured({transparent()})));
  return true;
}

bool budgets() {
  const auto limit = [](const Fixture& file) {
    const auto result = read(file);
    return !result && result.error().code == ErrorCode::asset_too_large;
  };
  CHECK(limit(textured({too_wide()})));
  CHECK(limit(textured({corners(), full_image()})));
  // A second texture binding of the exact same image still fits at the
  // pixel limit and both primitives use just one mesh-local slot.
  auto full = textured({full_image()});
  full.json = changed(full.json, R"({"sampler":0,"source":0})",
      R"({"sampler":0,"source":0},{"sampler":0,"source":0})");
  full.json = changed(full.json, R"("index":0}}})",
      R"("index":0}}},{"pbrMetallicRoughness":{"baseColorTexture":{"index":1}}})");
  full.json = changed(full.json, R"("material":0})",
      R"("material":0},{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"material":1})");
  const auto shared = read(full);
  CHECK(shared && shared->front().textures.size() == 1 && shared->front().vertices[3].texture == 1);
  CHECK(read(textured(std::vector<Bytes>(16, corners()))));
  CHECK(limit(textured(std::vector<Bytes>(17, corners()))));
  return true;
}
} // namespace

int main() { return accepted() && material_slots() && rejected() && budgets() ? 0 : 1; }

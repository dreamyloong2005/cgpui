#include "cgpui/scene3d/gltf.hpp"
#include "gltf_texture_fixture.hpp"
#include "../../src/scene_gltf/geometry_internal.hpp"
#include "../../src/scene_gltf/json_string_internal.hpp"
#include "../../src/scene_gltf/nodes_internal.hpp"
#include "../../src/scene_gltf/textures_internal.hpp"

#include <iostream>
#include <stop_token>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using namespace gltf_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool cancelled(const Error& error) {
  return error.code == ErrorCode::invalid_argument && error.message == "scene model load cancelled";
}

bool cancelled(const Result<std::vector<Mesh>>& result) {
  return !result && cancelled(result.error());
}

bool interrupted(auto action) {
  try {
    action();
  } catch (const Error& error) {
    return cancelled(error);
  }
  return false;
}

bool entry_points() {
  std::stop_source request;
  const auto stop = request.get_token();
  const auto [json, bytes] = textured({corners()});
  const auto packed = glb(changed(json, R"("uri":"mesh.bin",)", ""), bytes);
  CHECK(load_glb(packed, stop));
  CHECK(load_gltf(json, "mesh.bin", bytes, stop));

  CHECK(request.request_stop());
  CHECK(cancelled(load_glb(packed, stop)));
  CHECK(cancelled(load_gltf(json, "mesh.bin", bytes, stop)));
  // The entry check also comes before container validation. Cancellation
  // must not leak to a new request or a default-token synchronous call.
  CHECK(cancelled(load_glb({}, stop)));
  CHECK(cancelled(load_gltf("", "", {}, stop)));
  CHECK(load_glb(packed));
  std::stop_source replacement;
  CHECK(load_gltf(json, "mesh.bin", bytes, replacement.get_token()));
  const auto malformed = load_glb({}, replacement.get_token());
  CHECK(!malformed && !cancelled(malformed));
  return true;
}

// Enter individual stages directly: an entry-only token check must not
// make these tests pass. No sleep, host scheduling or timing assumption.
bool stages() {
  std::stop_source request;
  CHECK(request.request_stop());
  const auto stop = request.get_token();
  CHECK(interrupted([&] { (void)gltf::parse_json("[]", stop); }));
  const auto text = "\"" + std::string(8192, 'x') + "\"";
  std::string_view input{text};
  CHECK(interrupted([&] { (void)gltf::read_json_string(input, stop); }));
  CHECK(!input.empty() && input.size() < text.size());

  const auto [json, bytes] = textured({corners()});
  const auto root = gltf::parse_json(json);
  std::vector<gltf::BufferView> views{{0, 72, 24, 0}, {72, 24, 0, 0}, {96, 75, 0, 0}};
  CHECK(interrupted([&] { (void)gltf::read_textures(root, bytes, views, stop); }));

  const auto data = binary();
  const auto triangle = gltf::parse_json(document());
  CHECK(interrupted([&] { (void)gltf::mesh_transforms(triangle, stop); }));
  auto transformed = gltf::geometry(triangle, data, {});
  gltf::Transform move;
  move.origin = {2, 3, 4};
  CHECK(interrupted([&] { gltf::bake_transform(transformed.front(), move, stop); }));
  CHECK(transformed.front().vertices[0].position[0] == -1);
  const auto decoded = gltf::geometry_input(triangle, data, {});
  const auto& items = decoded.accessors;
  Mesh out;
  CHECK(interrupted([&] { gltf::append_vertices(out, items[0], items[1], nullptr, {1, 1, 1}, 0, stop); }));
  CHECK(interrupted([&] { gltf::append_indices(out, &items[2], 0, 3, stop); }));
  CHECK(interrupted([&] { gltf::append_indices(out, nullptr, 0, 3, stop); }));
  CHECK(out.vertices.empty() && out.indices.empty());
  return true;
}
} // namespace

int main() { return entry_points() && stages() ? 0 : 1; }

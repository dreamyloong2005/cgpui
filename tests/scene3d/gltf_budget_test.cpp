#include "cgpui/scene3d/gltf.hpp"
#include "fixture.hpp"

#include <bit>
#include <iostream>
#include <tuple>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;
using namespace gltf_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

std::string repeat_primitive(std::string json, unsigned count) {
  const std::string_view begin = "\"primitives\":[";
  const auto start = json.find(begin) + begin.size();
  const auto length = json.find(']', start) - start;
  const auto one = json.substr(start, length);
  auto repeated = one;
  while (--count) repeated += "," + one;
  return json.replace(start, length, repeated);
}

std::string multiply_vertices(unsigned copies) {
  auto json = document(0);
  for (const auto& [prefix, original, value] : {
          std::tuple{"\"count\":", 3u, copies * 3}, std::tuple{"\"byteLength\":", 72u, copies * 72}}) {
    const auto token = prefix + std::to_string(original);
    for (auto pos = json.find(token); pos != std::string::npos; pos = json.find(token, pos + 1))
      json.replace(pos, token.size(), prefix + std::to_string(value));
  }
  return json;
}

bool expanded_budget() {
  // 8190 vertices fit 32 times. An extra primitive referencing the very
  // same bytes overflows the global vertex budget, not the input limit.
  constexpr unsigned copies = 2730;
  const auto triangle = binary(0);
  Bytes vertices;
  for (unsigned i = 0; i < copies; ++i) vertices.insert(vertices.end(), triangle.begin(), triangle.end());
  const auto json = multiply_vertices(copies);
  const auto packed = load_gltf(repeat_primitive(json, 32), "mesh.bin", vertices);
  CHECK(packed && packed->front().vertices.size() == copies * 3 * 32);
  const auto overflow = load_gltf(repeat_primitive(json, 33), "mesh.bin", vertices);
  CHECK(!overflow && overflow.error().code == ErrorCode::asset_too_large);

  // The index budget is independent: three vertices repeated with a much
  // larger local index stream. 32769 x 24 = 786456, just above 786432.
  auto indexed = document(2);
  auto bytes = binary(0);
  for (unsigned i = 0; i < 32769; ++i) append(bytes, i % 3, 2);
  indexed = changed(indexed, "\"byteLength\":78", "\"byteLength\":65610");
  indexed = changed(indexed, "\"byteLength\":6}", "\"byteLength\":65538}");
  indexed = changed(indexed, "\"count\":3,\"type\":\"SCALAR\"", "\"count\":32769,\"type\":\"SCALAR\"");
  CHECK(load_gltf(repeat_primitive(indexed, 23), "mesh.bin", bytes));
  const auto too_many = load_gltf(repeat_primitive(indexed, 24), "mesh.bin", bytes);
  CHECK(!too_many && too_many.error().code == ErrorCode::asset_too_large);
  return true;
}

bool position_precision() {
  // A translation within the coordinate limit can still round all three
  // x values to a single float. The surviving y extent hides this in the AABB.
  const auto far = [](std::string json) {
    return changed(json, R"({"mesh":0})", R"({"mesh":0,"translation":[99999992,0,0]})");
  };
  const auto json = far(document());
  const auto collapsed = load_gltf(json, "mesh.bin", binary());
  CHECK(!collapsed && collapsed.error().code == ErrorCode::invalid_argument);
  auto distinct = binary();
  put(distinct, 28, 0); // y = -1, 0, 1: three distinct but now collinear points.
  CHECK(!load_gltf(json, "mesh.bin", distinct));
  const auto packed = load_glb(glb(far(document(0, false)), binary(0)));
  CHECK(!packed && packed.error().code == ErrorCode::invalid_argument);
  CHECK(load_gltf(changed(json, "[99999992,0,0]", "[0,0,99999992]"), "mesh.bin", binary()));

  // Only newly lost faces are disallowed. The original repeated index is
  // legal, and the transform must not impose a minimum triangle size.
  auto repeated = binary();
  repeated.at(72) = 0;
  CHECK(load_gltf(json, "mesh.bin", repeated));
  put(distinct, 28, std::bit_cast<std::uint32_t>(1.f));
  put(distinct, 52, 0); // Already collinear in the input: y = x.
  CHECK(load_gltf(json, "mesh.bin", distinct));
  CHECK(load_gltf(changed(document(), R"({"mesh":0})", R"({"mesh":0,"scale":[-1e-30,1e-30,1]})"),
                  "mesh.bin", binary()));
  return true;
}
} // namespace

int main() { return expanded_budget() && position_precision() ? 0 : 1; }

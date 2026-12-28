#include "fixture.hpp"

#include <iostream>
#include <limits>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  mesh_fixture::Triangle input;
  auto d = input.descriptor();
  auto pass = MeshPass::create(d);
  CHECK(pass && (*pass)->ranges.size() == 1 && (*pass)->ranges[0].index_count == 3);
  const auto rejects = [](const MeshDescriptor& bad) {
    auto error = MeshPass::create(bad);
    return !error && error.error().code == ErrorCode::invalid_argument && !error.error().message.empty();
  };
  input.indices[1] = 3;
  CHECK(rejects(d) && (*pass)->indices[1] == 1);
  input.indices[1] = UINT32_MAX;
  CHECK(rejects(d));
  input.indices[1] = 1;
  for (float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
    input.vertices[1] = bad;
    CHECK(rejects(d) && (*pass)->vertices[1] == -1);
    input.vertices[1] = -1;
    auto copy = d;
    copy.params[15] = bad;
    CHECK(rejects(copy));
    copy = d;
    copy.clear.b = bad;
    CHECK(rejects(copy));
  }
  for (MeshLayout bad : std::array<MeshLayout, 9>{{
      {24,0,12}, {28,0,8}, {28,4,12}, {32,2,16}, {31,0,12}, {28,20,0},
      {28,UINT32_MAX-3,0}, {28,0,UINT32_MAX-3}, {260,0,12}}}) {
    auto copy = d;
    copy.layout = bad;
    CHECK(rejects(copy));
  }
  d.layout = {28,16,0};
  CHECK(MeshPass::create(d));
  for (auto range : std::array<MeshRange, 6>{{{0,0}, {0,1}, {1,3}, {3,3}, {UINT32_MAX,3}, {0,UINT32_MAX}}}) {
    auto copy = d;
    copy.ranges = std::span{&range, 1};
    CHECK(rejects(copy));
  }
  std::vector<MeshRange> ranges(257, {0,3});
  d.ranges = ranges;
  CHECK(rejects(d));
  d.ranges = std::span{ranges}.first(256);
  auto many = MeshPass::create(d);
  ranges[0].index_count = 0;
  CHECK(many && (*many)->ranges[0].index_count == 3);
  std::vector<std::uint32_t> indices(3 * 262144, 0);
  d.indices = indices;
  d.ranges = {};
  CHECK(MeshPass::create(d));
  ranges = {{0,3 * 262144}, {0,3}};
  d.ranges = ranges;
  CHECK(rejects(d));
  d = input.descriptor();
  const auto invalid = [&](auto mutate) {
    auto copy = d;
    mutate(copy);
    return rejects(copy);
  };
  CHECK(invalid([](auto& x) { x.depth = static_cast<MeshDepth>(100); }));
  CHECK(invalid([](auto& x) { x.blend = static_cast<MeshBlend>(-1); }));
  CHECK(invalid([](auto& x) { x.clear.a = .5F; }));
  CHECK(invalid([](auto& x) { x.program.reset(); }));
  CHECK(invalid([](auto& x) { x.width = 0; }));
  CHECK(invalid([](auto& x) { x.width = 4097; }));
  CHECK(invalid([](auto& x) { x.width = 2048; x.height = 2049; }));
  CHECK(invalid([](auto& x) { x.indices = x.indices.first(2); }));
  CHECK(invalid([](auto& x) { x.vertices = x.vertices.first(20); }));
  CHECK(invalid([](auto& x) { x.vertices = {}; }));
  CHECK(invalid([](auto& x) { x.indices = {}; }));
  CHECK(!MeshPass::support(RendererBackend::unknown));
  const auto metal = MeshPass::support(RendererBackend::metal);
#if defined(__APPLE__) && TARGET_OS_OSX
  CHECK(metal);
#else
  CHECK(!metal && metal.error().code == ErrorCode::unsupported_platform);
#endif
#ifdef _WIN32
  CHECK(MeshPass::support(RendererBackend::dx12));
#else
  CHECK(!MeshPass::support(RendererBackend::dx12));
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  CHECK(MeshPass::support(RendererBackend::vulkan));
#endif
  return 0;
}

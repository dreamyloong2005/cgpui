#include "../renderer/metal/metal_pixel_test_support.hpp"
#include "cgpui/renderer/mesh_pass.hpp"
#include "metal_fixture.hpp"

#include <array>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace cgpui;

// Independent trusted shaders exercise the S3 buffer ABI without generated code.
constexpr auto vertex = R"(#include <metal_stdlib>
using namespace metal;
struct Out { float4 position [[position]]; float4 color [[user(COLOR)]]; };
struct Params { float4 slots[4]; };
[[vertex]] Out vertex_main(uint i [[vertex_id]], const device float* data [[buffer(0)]],
                           constant Params& params [[buffer(1)]], constant uint4& layout [[buffer(2)]]) {
  if (any(layout != uint4(10,6,1,0))) return {float4(2,2,0,1), float4(0)};
  uint p = i * layout.x + layout.y, c = i * layout.x + layout.z;
  return {float4(data[p],data[p+1],data[p+2],1) + params.slots[0],
          float4(data[c],data[c+1],data[c+2],data[c+3])};
}
)";
constexpr auto fragment = R"(#include <metal_stdlib>
using namespace metal;
struct In { float4 color [[user(COLOR)]]; };
struct Params { float4 slots[4]; };
[[fragment]] float4 fragment_main(In v [[stage_in]], constant Params& params [[buffer(0)]]) {
  return v.color * params.slots[3];
}
)";

MeshPass::Handle tile(const MeshProgram::Handle& program, bool blend) {
  std::vector<float> vertices;
  const auto quad = [&](float start, float end, float z, Color color) {
    for (Point pt : {Point{start,start}, Point{end,start}, Point{end,end}, Point{start,end}})
      vertices.insert(vertices.end(), {9, color.r,color.g,color.b,color.a, 8,
                                       pt.x / 16 - 1, 1 - pt.y / 16, z, 7});
  };
  quad(8, 28, .25F, {1,0,0,.5F});
  quad(0, 20, .75F, {0,0,1,1});
  quad(10, 18, .5F, {0,1,0,1});
  constexpr std::uint32_t indices[]{0,1,2,0,2,3, 4,5,6,4,6,7, 8,9,10,8,10,11};
  // Draw blue first, then half-alpha red. Green is behind red but in front of blue.
  constexpr MeshRange ranges[]{{6,6}, {0,6}, {12,6}};
  return MeshPass::create({.width = 32, .height = 32, .program = program, .layout = {40,24,4},
      .vertices = vertices, .indices = indices, .ranges = ranges,
      .depth = blend ? MeshDepth::less : MeshDepth::always,
      .blend = blend ? MeshBlend::source_over : MeshBlend::opaque,
      .params = {.125F,-.125F,0,0, 0,0,0,0, 0,0,0,0, 1,.5F,1,1}}).value_or(nullptr);
}

bool submit(Renderer& renderer, const MeshPass::Handle& left, const MeshPass::Handle& right, bool reject = false) {
  @autoreleasepool {
    auto frame = renderer.begin_frame();
    if (!frame || !(*frame)->request_pixel_capture()) return false;
    (*frame)->clear({1,1,1,1});
    const auto draw = [&](float x, const MeshPass::Handle& mesh) {
      (*frame)->draw_image({.bounds = {{x,16},{32,32}},
          .asset = {.id = {7}, .logical_size = {32,32}, .pixel_width = 32, .pixel_height = 32},
          .sampling = ImageSamplingMode::nearest, .mesh = mesh});
    };
    draw(0, left);
    draw(32, right);
    auto result = (*frame)->present();
    if (reject) return !result && result.error().code == ErrorCode::renderer_initialization_failed;
    if (!result) std::cerr << result.error().message << '\n';
    return result.has_value();
  }
}

bool pixels_match(Renderer& renderer, bool reversed) {
  const auto* pixels = renderer.last_frame_pixels();
  if (!pixels || pixels->width != 64 || pixels->height != 64 ||
      pixels->encoding != RendererFramePixelEncoding::linear) return false;
  using Pixel = std::array<std::uint8_t, 4>;
  // The vertex offset moves each edge right and down two pixels. Compare
  // every pixel, including the opaque clear and the frame outside both tiles.
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      const int u = x % 32, v = y - 16;
      const bool blend = (x < 32) != reversed;
      const auto inside = [=](int a, int b) { return u >= a && u < b && v >= a && v < b; };
      Pixel p = v < 0 || v >= 32 ? Pixel{255,255,255,255} : Pixel{0,0,0,255};
      if (inside(2,22)) p = {0,0,255,255};
      if (inside(10,30)) p = blend ? Pixel{128,0,std::uint8_t(p[2] / 2),255} : Pixel{255,0,0,255};
      if (!blend && inside(12,20)) p = {0,128,0,255};
      if (!cgpui_test::metal_pixel_near(*pixels, x, y, p)) {
        std::cerr << "Metal S3 pixel mismatch at " << x << ',' << y << " reversed=" << reversed << '\n';
        return false;
      }
    }
  }
  return true;
}
} // namespace

int main() {
  using namespace cgpui;
  @autoreleasepool {
    cgpui_test::MetalPixelTestSurface surface;
    if (!surface.valid() || !MeshPass::support(RendererBackend::metal)) return 1;
    auto renderer = create_renderer({.native_surface = surface.surface(), .framebuffer_size = {64,64}, .scale = {1}});
    if (!renderer) return 2;
    const auto info = (*renderer)->backend_info();
    if (info.backend != RendererBackend::metal || info.software_adapter || !info.fallback_reason.empty()) return 2;
    auto good = MeshProgram::load(mesh_fixture::metal_package(vertex, fragment));
    auto broken = MeshProgram::load(mesh_fixture::metal_package(vertex, std::string(fragment) + "#error rejected\n"));
    if (!good || !broken) return 3;
    auto blend = tile(*good, true), opaque = tile(*good, false), bad = tile(*broken, false);
    if (!blend || !opaque || !bad) return 4;
    if (!submit(**renderer, blend, opaque) || !pixels_match(**renderer, false)) return 5;
    if (!submit(**renderer, opaque, blend) || !pixels_match(**renderer, true)) return 6;
    const auto previous = (*renderer)->last_frame_pixels()->rgba8;
    if (!submit(**renderer, blend, bad, true) || !(*renderer)->last_frame_pixels() ||
        (*renderer)->last_frame_pixels()->rgba8 != previous || bad->renders() || bad->reuses()) return 7;
    for (const auto& pass : {blend, opaque})
      if (pass->renders() != 1 || pass->reuses() != 1) return 8;
    // A fresh capture in the original order cannot pass with stale pixels.
    if (!submit(**renderer, blend, opaque) || !pixels_match(**renderer, false)) return 9;
    for (const auto& pass : {blend, opaque})
      if (pass->renders() + pass->reuses() != 3) return 10;
    return 0;
  }
}

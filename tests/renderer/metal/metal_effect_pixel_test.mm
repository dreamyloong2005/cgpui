#include "metal_pixel_test_support.hpp"
#include "cgpui/renderer/effect_draw.hpp"

#include <string>
#include <vector>

namespace {
using namespace cgpui;

// Independent, trusted MSL for the native ABI test. The Slang toolchain and
// its generated wrappers are deliberately not involved in this comparison.
constexpr auto vertex = R"(#include <metal_stdlib>
using namespace metal;
struct Out { float4 position [[position]]; float2 uv [[user(TEXCOORD)]]; };
[[vertex]] Out vertex_main(uint i [[vertex_id]], const device float4* vertices [[buffer(0)]],
                           constant float2& size [[buffer(1)]]) {
  float4 v = vertices[i];
  return {float4(v.xy / size * float2(2,-2) + float2(-1,1), 0, 1), v.zw};
}
)";
constexpr auto fragment = R"(#include <metal_stdlib>
using namespace metal;
struct In { float4 position [[position]]; float2 uv [[user(TEXCOORD)]]; };
struct Block { float4 info; float4 coverage; float4 slots[8]; };
[[fragment]] float4 fragment_main(In v [[stage_in]], constant Block& block [[buffer(0)]]) {
  if (any(block.info != float4(16, 8, 2, 42))) return float4(1,0,1,1);
  float4 c = v.uv.x < 0.5 ? block.slots[0] : block.slots[7];
  return float4(c.rgb, c.a * block.coverage.x);
}
)";

Result<EffectHandle> program(bool broken) {
  std::vector<std::byte> bytes;
  const auto word = [&](std::uint32_t value) {
    for (unsigned i = 0; i < 32; i += 8) bytes.push_back(std::byte((value >> i) & 255));
  };
  const auto stage = [&](unsigned tag, std::string text) {
    while (text.size() % 4) text += ' ';
    std::uint32_t hash = 2166136261u;
    for (unsigned char c : text) hash = (hash ^ c) * 16777619u;
    word(tag);
    word(static_cast<std::uint32_t>(text.size()));
    word(hash);
    for (unsigned char c : text) bytes.push_back(std::byte(c));
  };
  word(0x46454743); // CGEF
  word(2);
  word(3);
  stage(5, vertex);
  stage(6, std::string(fragment) + (broken ? "#error rejected_candidate\n" : ""));
  return EffectProgram::load(bytes);
}

bool paint(Renderer& renderer, const EffectHandle& effect) {
  auto frame = renderer.begin_frame();
  if (!frame || !(*frame)->request_pixel_capture()) return false;
  (*frame)->clear({0,0,0,1});
  EffectDraw draw{.fallback = {.rect = {{4,4},{16,8}}, .color = {1,0,1,1},
                               .clip_rect = Rect{{6,4},{12,8}}, .metadata = {.opacity = .5f}},
                  .program = effect, .time = 42};
  draw.params.v[0] = {1,0,0,1};
  draw.params.v[7] = {0,0,1,1};
  (*frame)->draw_effect(draw);
  draw.fallback.clip_rect = Rect{};
  (*frame)->draw_effect(draw);
  draw.fallback.clip_rect.reset();
  draw.fallback.metadata = {.transform = AffineTransform::translation(0, 12)};
  draw.params.v[0] = {0,1,0,1};
  draw.params.v[7] = {1,1,0,1};
  (*frame)->draw_effect(draw);
  if (!(*frame)->present()) return false;
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  const auto* pixels = renderer.last_frame_pixels();
  using cgpui_test::metal_pixel_near;
  return stats && stats->planned_draws.effect_count == 3 && stats->submitted_draws.effect_count == 2 &&
         stats->work.submitted_work.batch_count == 2 && stats->work.submitted_work.draw_count == 2 &&
         pixels && metal_pixel_near(*pixels, 10, 16, {0,0,0,255}) &&
         metal_pixel_near(*pixels, 14, 16, {128,0,0,255}) &&
         metal_pixel_near(*pixels, 34, 16, {0,0,128,255}) &&
         metal_pixel_near(*pixels, 38, 16, {0,0,0,255}) &&
         metal_pixel_near(*pixels, 10, 40, {0,255,0,255}) &&
         metal_pixel_near(*pixels, 38, 40, {255,255,0,255});
}
} // namespace

int main() {
  @autoreleasepool {
    cgpui_test::MetalPixelTestSurface surface;
    if (!surface.valid()) return 1;
    auto renderer = cgpui::create_renderer({.native_surface = surface.surface(),
                                            .framebuffer_size = {64,64}, .scale = {2}});
    if (!renderer || (*renderer)->backend_info().backend != cgpui::RendererBackend::metal ||
        !(*renderer)->effect_support().supported) return 2;
    auto good = program(false), broken = program(true);
    if (!good || !broken || !(*renderer)->prepare_effect(*good)) return 3;
    // The envelope is intact; the native compiler, not the loader, must reject this candidate.
    const auto result = (*renderer)->prepare_effect(*broken);
    if (result || result.error().code != cgpui::ErrorCode::renderer_initialization_failed) return 4;
    if (!(*renderer)->prepare_effect(*good) || !paint(**renderer, *good)) return 5;
    return 0;
  }
}

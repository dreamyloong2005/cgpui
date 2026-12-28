#include "../renderer/metal/metal_pixel_test_support.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/renderer/render_graph.hpp"
#include "geometry.hpp"
#include "metal_fixture.hpp"

#include <array>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace cgpui;
using Row = std::vector<MeshPass::Handle>;
enum Tile : unsigned { second, tinted, plain, first };

// Independent trusted MSL. Only the packaging helper is shared with CPU fixtures.
constexpr auto vertex = R"(#include <metal_stdlib>
using namespace metal;
[[vertex]] float4 vertex_main(uint i [[vertex_id]], const device float* data [[buffer(0)]],
                              constant uint4& layout [[buffer(2)]]) {
  if (any(layout != uint4(7,0,3,0))) return float4(2,2,0,1);
  uint p = i * layout.x + layout.y;
  return float4(data[p], data[p+1], data[p+2], 1);
}
)";
constexpr auto pattern = R"(#include <metal_stdlib>
using namespace metal;
[[fragment]] float4 fragment_main(float4 position [[position]]) {
  uint2 p = uint2(position.xy);
  return float4(p.x < 11 ? 1 : 0, p.y >= 23 ? 1 : 0, p.x == 25 && p.y == 4 ? 1 : 0, 1);
}
)";
constexpr auto sample = R"(#include <metal_stdlib>
using namespace metal;
[[fragment]] float4 fragment_main(float4 position [[position]], texture2d<float, access::sample> src [[texture(0)]],
                                  constant float4& tint [[buffer(0)]]) {
  return src.read(uint2(position.xy), 0).bgra * tint;
}
)";

ImageFilter::Handle filtered() {
  std::array<std::uint8_t, 32 * 32 * 4> rgba{};
  for (unsigned y = 0; y < 32; ++y) {
    for (unsigned x = 0; x < 32; ++x) {
      const unsigned i = (y * 32 + x) * 4;
      rgba[i] = x < 7 ? 192 : 0;
      rgba[i + 1] = x == 21 && y == 4 ? 128 : 0;
      rgba[i + 2] = y >= 19 ? 160 : 0;
      rgba[i + 3] = 255;
    }
  }
  return ImageFilter::create(32, 32, rgba).value_or(nullptr);
}

Row record(const MeshPass::Handle& source, const ImageFilter::Handle& filter,
           const MeshProgram::Handle& read, const MeshProgram::Handle& last) {
  RenderGraph graph;
  auto input = graph.image(), once = graph.image(), twice = graph.image();
  auto original = graph.image(), changed = graph.image();
  if (!input || !once || !twice || !original || !changed) return {};
  // Consumers first: filter -> first -> second, standalone mesh -> tinted.
  auto draw = [&](GraphImage out, GraphImage in, const MeshProgram::Handle& program, Color color) {
    auto desc = lab::graph::quad(program);
    desc.params = {color.r, color.g, color.b, 1};
    auto pass = graph.declare_pass({out, in});
    return pass && pass->draw(out, in, desc);
  };
  if (!draw(*twice, *once, read, {.5F,1,1}) || !draw(*changed, *original, last, {1,.5F,.25F}) ||
      !draw(*once, *input, read, {1,.5F,1})) return {};
  auto image = graph.declare_pass({*input}), mesh = graph.declare_pass({*original});
  if (!image || !image->filter(*input, filter) || !mesh || !mesh->draw(*original, source)) return {};
  const std::array outputs{*twice, *changed, *original, *once};
  return graph.compile(outputs).value_or(Row{});
}

using Pixel = std::array<std::uint8_t, 4>;
Pixel expected(unsigned tile, int x, int y) {
  if (tile == plain || tile == tinted) {
    const std::uint8_t r = x < 11 ? 255 : 0, g = y >= 23 ? 255 : 0, b = x == 25 && y == 4 ? 255 : 0;
    return tile == plain ? Pixel{r,g,b,255} : Pixel{b,std::uint8_t(g / 2),std::uint8_t(r / 4),255};
  }
  // Analytic [1,2,1]/4 taps on two step edges and an isolated green impulse.
  const std::uint8_t r = x < 6 ? 192 : x == 6 ? 144 : x == 7 ? 48 : 0;
  const std::uint8_t b = y < 18 ? 0 : y == 18 ? 40 : y == 19 ? 120 : 160;
  const auto tap = [](int d) { return d == 0 ? 2 : d == 1 || d == -1 ? 1 : 0; };
  const auto g = std::uint8_t(4 * tap(x - 21) * tap(y - 4));
  return tile == first ? Pixel{b,g,r,255} : Pixel{std::uint8_t(r / 2),g,b,255};
}

enum class Mode { visible, reject, clipped };
bool submit(Renderer& renderer, const Row& row, unsigned rotate, Mode mode = Mode::visible) {
  @autoreleasepool {
    auto frame = renderer.begin_frame();
    if (!frame || !(*frame)->request_pixel_capture()) return false;
    (*frame)->clear({1,0,1,1});
    const auto clip = mode == Mode::clipped ? std::optional{Rect{}} : std::nullopt;
    for (unsigned i = 0; i < 4; ++i)
      (*frame)->draw_image({.bounds = {{float(i % 2 * 32),float(i / 2 * 32)},{32,32}},
          .asset = {.id = {7}, .logical_size = {32,32}, .pixel_width = 32, .pixel_height = 32},
          .sampling = ImageSamplingMode::nearest, .clip_rect = clip, .mesh = row[(i + rotate) % 4]});
    const auto result = (*frame)->present();
    if (mode == Mode::reject) return !result && result.error().code == ErrorCode::renderer_initialization_failed;
    if (!result) { std::cerr << result.error().message << '\n'; return false; }
    const auto* pixels = renderer.last_frame_pixels();
    if (!pixels || pixels->width != 64 || pixels->height != 64 ||
        pixels->encoding != RendererFramePixelEncoding::linear) return false;
    if (mode == Mode::clipped) {
      const auto* stats = renderer.last_frame_diagnostic_snapshot();
      if (!stats || stats->planned_draws.image_count != 4 || stats->submitted_draws.image_count != 0) return false;
      const auto& work = stats->work;
      return work.planned_work.batch_count == 1 && work.planned_work.draw_count == 4 &&
             work.submitted_work.batch_count == 1 && work.submitted_work.command_count == 1 &&
             work.submitted_work.draw_count == 0 && work.pending_draw_count == 4 &&
             cgpui_test::metal_pixel_near(*pixels, 16, 16, {255,0,255,255});
    }
    for (unsigned y = 0; y < 64; ++y) {
      for (unsigned x = 0; x < 64; ++x) {
        const auto tile = (x / 32 + 2 * (y / 32) + rotate) % 4;
        if (!cgpui_test::metal_pixel_near(*pixels, x, y, expected(tile, x % 32, y % 32), 2)) {
          std::cerr << "Metal S5 mismatch at " << x << ',' << y << " tile=" << tile << '\n';
          return false;
        }
      }
    }
    return true;
  }
}

bool published(const Row& row, const ImageFilter::Handle& filter, unsigned count) {
  for (auto i : {first, second, tinted})
    if (row[i]->renders() != count || row[i]->reuses()) return false;
  return filter->renders() == count && row[plain]->renders() == 1 && row[plain]->reuses() == count - 1;
}
} // namespace

int main() {
  using namespace cgpui;
  @autoreleasepool {
    cgpui_test::MetalPixelTestSurface surface;
    if (!surface.valid() || !ImageFilter::support(RendererBackend::metal)) return 1;
    auto renderer = create_renderer({.native_surface = surface.surface(), .framebuffer_size = {64,64}, .scale = {1}});
    if (!renderer) return 2;
    const auto info = (*renderer)->backend_info();
    if (info.backend != RendererBackend::metal || info.software_adapter || !info.fallback_reason.empty()) return 2;
    auto base = MeshProgram::load(mesh_fixture::metal_package(vertex, pattern));
    auto good = RenderGraph::load_mesh(lab::graph::metal_stages(vertex, sample));
    auto bad = RenderGraph::load_mesh(lab::graph::metal_stages(vertex, std::string(sample) + "#error rejected\n"));
    if (!base || !good || !bad) return 3;
    auto source = MeshPass::create(lab::graph::quad(*base));
    auto filter = filtered();
    if (!source || !filter) return 4;
    const auto row = record(*source, filter, *good, *good);
    auto rejected = record(*source, filter, *good, *bad);
    if (row.size() != 4 || rejected.size() != 4) return 5;
    if (!submit(**renderer, row, 0) || !published(row, filter, 1)) return 6;
    if (!submit(**renderer, row, 1) || !published(row, filter, 2)) return 7;
    const auto previous = (*renderer)->last_frame_pixels()->rgba8;
    if (!submit(**renderer, rejected, 0, Mode::reject) || !(*renderer)->last_frame_pixels() ||
        (*renderer)->last_frame_pixels()->rgba8 != previous || !published(row, filter, 2)) return 8;
    for (auto i : {first, second, tinted})
      if (rejected[i]->renders() || rejected[i]->reuses()) return 9;
    if (!submit(**renderer, row, 3) || !published(row, filter, 3)) return 10;
    return submit(**renderer, row, 0, Mode::clipped) && published(row, filter, 3) ? 0 : 11;
  }
}

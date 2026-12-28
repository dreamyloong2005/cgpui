#include "metal_fixture.hpp"
#include "../renderer/metal/metal_pixel_test_support.hpp"
#include "../../src/renderer/compute_resource_observer_internal.hpp"
#include "cgpui/renderer/compute_pass.hpp"

#include <algorithm>

namespace {
using namespace cgpui;
using Job = ComputePass::Handle;
using Row = std::array<Job, 3>;

// Independent of the Slang wrapper. A fourth, unwritten bucket tests the
// zero fill; the third bucket intentionally wraps UINT32_MAX + 3 to two.
constexpr auto header = R"(#include <metal_stdlib>
using namespace metal;
struct Params { uint count, bins, width, height; uint4 user; };
)";
constexpr auto kernel = R"((uint i [[thread_position_in_grid]],
    uint3 group [[threads_per_threadgroup]], const device uint* input [[buffer(0)]],
    device atomic_uint* sums [[buffer(1)]], constant Params& p [[buffer(2)]]) {
  if (i >= p.count || any(group != uint3(p.user.x, 1, 1))) return;
  uint v = input[i];
  atomic_fetch_add_explicit(sums + min(v, 2u), v == 2 ? 0xffffffffu : (v == 3 ? 3u : 1u), memory_order_relaxed);
}
)";
constexpr auto vertex = R"(
[[vertex]] float4 vertex_main(uint i [[vertex_id]]) {
  return float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1);
}
)";
constexpr auto fragment = R"(
[[fragment]] float4 fragment_main(float4 position [[position]], const device uint* sums [[buffer(0)]],
                                  constant Params& p [[buffer(1)]]) {
  if (p.width != 4 || p.height != 32 || p.bins != 4 || p.user.w != 59) return float4(1,0,1,1);
  uint2 pixel = uint2(position.xy);
  float bit = float((sums[pixel.x] >> pixel.y) & 1u);
  return float4(bit, bit, bit, 1);
}
)";

ComputeProgram::Handle program(unsigned width, bool broken = false) {
  auto cs = std::string(header) + "[[kernel]] void compute_main_" + std::to_string(width) + kernel;
  if (broken) cs += "#error reject_this_kernel\n";
  auto bytes = compute_fixture::metal_package(width, cs, std::string(header) + vertex, std::string(header) + fragment);
  return ComputeProgram::load(bytes).value_or(nullptr);
}

Job make(const ComputeProgram::Handle& p, bool changed = false) {
  if (!p) return {};
  const auto width = p->group_size();
  std::vector<std::uint32_t> data(width + 1);
  data[0] = 2;
  data[1] = 3;
  data.back() = 1; // First lane of the second group.
  if (changed) data[2] = 1;
  return ComputePass::create({4, 32, p, data, 4, {width, 0, 0, 59}}).value_or(nullptr);
}

struct Audit final : detail::ComputeResourceObserver {
  std::size_t allocations = 0, bytes = 0;
  std::array<unsigned,3> roles{};
  Audit() { current = this; }
  ~Audit() { current = nullptr; }
  void native_texture(detail::ComputeResource role, void* resource) noexcept override {
    ++allocations;
    const auto i = static_cast<unsigned>(role);
    if (resource && i < roles.size()) ++roles[i];
  }
  void vulkan_memory(detail::ComputeResource, std::uint64_t, bool) noexcept override {}
  void input_uploaded(std::size_t n) noexcept override { bytes += n; }
};

bool draw(Renderer& renderer, const Row& row, bool reject = false) {
  @autoreleasepool {
    auto frame = renderer.begin_frame();
    if (!frame || !(*frame)->request_pixel_capture()) return false;
    (*frame)->clear({0,0,1,1});
    for (unsigned i = 0; i < 4; ++i) {
      (*frame)->draw_image({.bounds = {{float(i * 16),0},{16,32}},
          .asset = {.id = {77}, .logical_size = {4,32}, .pixel_width = 4, .pixel_height = 32},
          .sampling = ImageSamplingMode::nearest, .compute = row[i % 3]});
    }
    const auto result = (*frame)->present();
    if (reject) return !result && result.error().code == ErrorCode::renderer_initialization_failed;
    if (!result) return false;
    const auto* pixels = renderer.last_frame_pixels();
    if (!pixels || !pixels->valid() || pixels->width != 64 || pixels->height != 64 ||
        pixels->encoding != RendererFramePixelEncoding::linear) return false;
    for (unsigned i = 0; i < 4; ++i) {
      const auto& input = row[i % 3]->input;
      const auto ones = static_cast<unsigned>(std::ranges::count(input, 1u));
      const std::uint32_t bins[]{static_cast<unsigned>(input.size()) - 2 - ones, ones, 2, 0};
      for (unsigned x = 0; x < 16; ++x) {
        for (unsigned y = 0; y < 32; ++y) {
          const std::uint8_t bit = (bins[x / 4] >> y) & 1u ? 255 : 0;
          if (!cgpui_test::metal_pixel_near(*pixels, i * 16 + x, y, {bit,bit,bit,255}, 0)) return false;
        }
      }
    }
    for (unsigned x = 0; x < 64; ++x)
      for (unsigned y = 32; y < 64; ++y)
        if (!cgpui_test::metal_pixel_near(*pixels, x, y, {0,0,255,255}, 0)) return false;
    return true;
  }
}
} // namespace

int main() {
  using namespace cgpui;
  @autoreleasepool {
    cgpui_test::MetalPixelTestSurface surface;
    if (!surface.valid() || !ComputePass::support(RendererBackend::metal)) return 1;
    auto renderer = create_renderer({.native_surface = surface.surface(), .framebuffer_size = {64,64}, .scale = {1}});
    if (!renderer) return 2;
    const auto info = (*renderer)->backend_info();
    if (info.backend != RendererBackend::metal || info.software_adapter || !info.fallback_reason.empty()) return 2;
    Row row{make(program(32)), make(program(64)), make(program(128))};
    for (const auto& job : row) if (!job || job->groups != 2) return 3;
    const auto bad = make(program(64, true));
    if (!bad || detail::ComputeResourceObserver::current) return 4;
    Audit audit;
    if (!draw(**renderer, row) || audit.bytes != 908 || audit.allocations != 9 ||
        audit.roles != std::array<unsigned,3>{3,3,3}) return 5;
    std::ranges::reverse(row);
    if (!draw(**renderer, row) || audit.bytes != 908 || audit.allocations != 9) return 6;
    const auto previous = (*renderer)->last_frame_pixels()->rgba8;
    if (!draw(**renderer, {row[0],bad,row[2]}, true) || bad->dispatches() || !(*renderer)->last_frame_pixels() ||
        (*renderer)->last_frame_pixels()->rgba8 != previous || audit.bytes != 908) return 7;
    for (const auto& job : row) if (job->dispatches() != 2) return 8;
    const auto old = row[1];
    row[1] = make(old->program, true);
    if (!row[1] || !draw(**renderer, row) || audit.bytes != 1168 || audit.allocations != 9) return 9;
    if (old->dispatches() != 2 || row[1]->dispatches() != 1 ||
        row[0]->dispatches() != 3 || row[2]->dispatches() != 3) return 10;
    return 0;
  }
}

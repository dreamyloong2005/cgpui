#include "recovery.hpp"
#include "geometry.hpp"
#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/renderer/render_graph.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../renderer/vulkan_device_recovery_hooks_test_support.hpp"

#include <array>
#include <iostream>
#include <optional>

namespace lab::graph {
namespace {
using namespace cgpui;
using namespace cgpui_test;

bool fail(const char* reason) {
  std::cerr << "S5 recovery: " << reason << '\n';
  return false;
}

constexpr unsigned heights[]{32, 16, 8, 1};
MeshPass::Handle snapshot(const ComputeProgram::Handle& bars, const MeshProgram::Handle& copy,
                          const MeshProgram::Handle& swap, bool mirror) {
  std::array<std::uint32_t, 129> input;
  input.fill(99); // ignored; the final partial group alone paints the shortest bar
  unsigned next = 0;
  for (unsigned i = 0; i < 3; ++i)
    for (unsigned j = 0; j < heights[i]; ++j) input[next++] = mirror ? 3 - i : i;
  input.back() = mirror ? 0 : 3;
  auto pass = ComputePass::create({32, 32, bars, input, 4, {32}});
  RenderGraph g;
  auto a = g.image(), b = g.image(), c = g.image();
  if (!pass || !a || !b || !c) return {};
  auto last = g.declare_pass({*c, *b}), first = g.declare_pass({*b, *a}), source = g.declare_pass({*a});
  auto one = quad(copy), two = quad(swap);
  one.params[1] = two.params[1] = .5F;
  if (!last || !first || !source || !last->draw(*c, *b, two) || !first->draw(*b, *a, one) ||
      !source->dispatch(*a, *pass)) return {};
  return g.compile(*c).value_or(nullptr);
}

bool counts(const MeshPass::Handle& root, unsigned n) {
  const auto& middle = root->mesh_input;
  return middle && middle->compute_input && middle->compute_input->dispatches() == n &&
         middle->renders() == n && root->renders() == n && !middle->reuses() && !root->reuses();
}

void draw(RenderFrame& frame, const MeshPass::Handle& top, const MeshPass::Handle& bottom = {}) {
  frame.clear({0, 0, 1, 1});
  auto tile = [&](const MeshPass::Handle& mesh, float x, float y) {
    frame.draw_image({.bounds = {{x, y}, {32, 32}},
        .asset = {.id = {77}, .logical_size = {32, 32}, .pixel_width = 32, .pixel_height = 32},
        .sampling = ImageSamplingMode::nearest, .mesh = mesh});
  };
  // Request the consumer before its shared producer, once per row.
  tile(top, 0, 0);
  tile(top->mesh_input, 32, 0);
  if (bottom) {
    tile(bottom, 0, 32);
    tile(bottom->mesh_input, 32, 32);
  }
}

bool capture(Renderer& owner, const MeshPass::Handle& top, unsigned n, const MeshPass::Handle& bottom = {}) {
  auto frame = wait_for_test_frame(owner);
  if (!frame || !(*frame)->request_pixel_capture()) return false;
  draw(**frame, top, bottom);
  if (auto ok = (*frame)->present(); !ok) return fail(ok.error().message.c_str());
  const auto* pixels = owner.last_frame_pixels();
  if (!pixels || !pixels->valid() || !counts(top, n) || (bottom && !counts(bottom, 1))) return false;
  LinearPixelCheck check{*pixels, "graph.recovery"};
  for (unsigned y = 0; y < 64; ++y) {
    for (unsigned x = 0; x < 64; ++x) {
      const auto bin = (x % 32) / 8;
      const bool background = y >= 32 && !bottom;
      const bool lit = y % 32 >= 32 - heights[y < 32 ? bin : 3 - bin];
      const std::uint8_t green = !background && lit ? (x < 32 ? 64 : 128) : 0;
      const std::uint8_t blue = background ? 255 : 0;
      if (!check.match(x, y, {0, green, blue, 255}, 2)) return false;
    }
  }
  return true;
}

bool same(const RendererFramePixels* actual, const RendererFramePixels& expected) {
  return actual && actual->valid() && actual->width == expected.width && actual->height == expected.height &&
         actual->encoding == expected.encoding && actual->rgba8 == expected.rgba8;
}

bool recreated(const VulkanRecoveryObservation& o) {
  return o.reliable && o.injected && o.safely_quiesced && o.device_attempts == 2 && o.devices_created == 2 &&
         o.devices_destroyed == 1 && o.live_devices == 1 && o.instances_created == 1 && !o.instances_destroyed &&
         o.surfaces_created == 1 && !o.surfaces_destroyed && o.initial_physical && o.latest_physical == o.initial_physical;
}
} // namespace

bool recovery(cgpui::RendererBackend expected, const cgpui::ComputeProgram::Handle& bars,
              const cgpui::MeshProgram::Handle& copy, const cgpui::MeshProgram::Handle& swap) {
  using namespace cgpui;
  using namespace cgpui_test;
  if (expected != RendererBackend::dx12 && expected != RendererBackend::vulkan) return fail("unknown backend");
  Dx12RecoveryDeadline deadline;
  Dx12Window window;
  if (!deadline.done || !window.hwnd) return fail("test window unavailable");
  std::optional<VulkanRecoveryHooks> hooks;
  if (expected == RendererBackend::vulkan && !hooks.emplace().installed()) return fail("Vulkan hooks unavailable");
  auto renderer = hooks ? create_vulkan_renderer(window.descriptor()) : create_dx12_renderer(window.descriptor());
  if (!renderer) return fail(renderer.error().message.c_str());
  auto& owner = **renderer;
  const auto before = owner.backend_info();
  if (before.backend != expected || before.software_adapter || !before.fallback_reason.empty())
    return fail("expected the requested hardware backend");
  const auto a = snapshot(bars, copy, swap, false), b = snapshot(bars, copy, swap, true);
  if (!a || !b || !counts(a, 0) || !counts(b, 0) || !capture(owner, a, 1)) return fail("initial graph");
  const auto baseline = *owner.last_frame_pixels();
  if (hooks) {
    // Reuse A's storage for B without submitting; A must still restore its inputs.
    auto pending = wait_for_test_frame(owner);
    if (!pending || !(*pending)->request_pixel_capture()) return fail("replacement frame");
    draw(**pending, b);
    hooks->arm(VulkanLossSite::acquire, VK_TIMEOUT);
    const auto result = (*pending)->present();
    if (result || result.error().code != ErrorCode::frame_acquisition_failed || !hooks->observation().injected ||
        !counts(a, 1) || !counts(b, 0) || !same(owner.last_frame_pixels(), baseline) ||
        owner.backend_info().device_generation != before.device_generation) return fail("abandoned graph");
  }
  if (!capture(owner, a, 2) || !same(owner.last_frame_pixels(), baseline) ||
      !owner.last_frame_diagnostic_snapshot()) return fail("repeat graph");
  const auto history = *owner.last_frame_diagnostic_snapshot();
  auto loss = wait_for_test_frame(owner);
  if (!loss || !(*loss)->request_pixel_capture()) return fail("pre-loss frame");
  draw(**loss, a, b);
  if (hooks) hooks->arm(VulkanLossSite::submit);
  else if (!dx12_remove_native_device(before)) return fail("test device removal");
  const auto result = (*loss)->present();
  if (result || result.error().code != ErrorCode::frame_retry_required) return fail("expected retry");
  loss->reset();
  const auto after = owner.backend_info();
  if (after.backend != expected || after.software_adapter || !after.fallback_reason.empty() ||
      after.adapter_luid != before.adapter_luid || after.adapter_name != before.adapter_name ||
      after.device_generation != before.device_generation + 1) return fail("device identity or generation");
  if (hooks ? !recreated(hooks->observation()) || !same(owner.last_frame_pixels(), baseline)
            : owner.last_frame_pixels() != nullptr) return fail("device cycle or capture history");
  if (!counts(a, 2) || !counts(b, 0) || !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history))
    return fail("unsubmitted graph published");
  if (!capture(owner, a, 3, b) || !capture(owner, a, 4) || !counts(b, 1) ||
      !same(owner.last_frame_pixels(), baseline) || owner.backend_info().device_generation != after.device_generation ||
      (!hooks && !dx12_recovered_native_device_clean(after))) return fail("rebuild or debug check");
  std::cout << "S5 recovery mode=" << (hooks ? "simulated-vulkan-submit-loss" : "dx12-test-device-removal")
            << " adapter=" << after.adapter_name << " generation=" << before.device_generation << "->"
            << after.device_generation << " graphs=" << a->renders() << "+" << b->renders() << '\n';
  return true;
}

} // namespace lab::graph

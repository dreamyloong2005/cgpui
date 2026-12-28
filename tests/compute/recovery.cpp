#include "recovery.hpp"
#include "cgpui/renderer/compute_pass.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../renderer/vulkan_device_recovery_hooks_test_support.hpp"

#include <array>
#include <iostream>
#include <optional>
#include <vector>

namespace lab::compute {
namespace {
using namespace cgpui;
using namespace cgpui_test;

bool fail(const char* reason) {
  std::cerr << "S4 recovery: " << reason << '\n';
  return false;
}

ComputePass::Handle histogram(const ComputeProgram::Handle& count, unsigned n, unsigned offset) {
  std::vector<std::uint32_t> input(n);
  for (unsigned i = 0; i < n; ++i) input[i] = i % 17;
  input.back() = 21; // Only the last partial workgroup contributes to this bin.
  return ComputePass::create({.width = 24, .height = 32, .program = count, .input = input,
      .output_count = 24, .user = {offset}}).value_or(nullptr);
}

ImageDraw tile(const ComputePass::Handle& pass, float x) {
  return {.bounds = {{x, 16}, {24, 32}},
          .asset = {.id = {77}, .logical_size = {24, 32}, .pixel_width = 24, .pixel_height = 32},
          .sampling = ImageSamplingMode::nearest, .compute = pass};
}

bool bins(LinearPixelCheck& check, const ComputePass& pass, unsigned x) {
  std::array<std::uint32_t, 24> expected{};
  for (const auto value : pass.input) ++expected[(value + pass.user[0]) % expected.size()];
  for (unsigned i = 0; i < expected.size(); ++i) {
    for (unsigned bit = 0; bit < 32; ++bit) {
      const std::uint8_t v = ((expected[i] >> bit) & 1u) ? 255 : 0;
      if (!check.match(x + i, 16 + bit, {v, v, v, 255}, 1)) return false;
    }
  }
  return true;
}

void draw(RenderFrame& frame, const ComputePass::Handle& pass, const ComputePass::Handle& extra) {
  frame.clear({0, 0, 1, 1});
  frame.draw_image(tile(pass, extra ? 36 : 4));
  if (extra) frame.draw_image(tile(extra, 4));
}

bool capture(Renderer& owner, const ComputePass::Handle& pass, const ComputePass::Handle& extra = {}) {
  const auto previous = pass->dispatches();
  const auto other = extra ? extra->dispatches() : 0;
  auto frame = wait_for_test_frame(owner);
  if (!frame || !(*frame)->request_pixel_capture()) return false;
  draw(**frame, pass, extra);
  if (auto ok = (*frame)->present(); !ok) return fail(ok.error().message.c_str());
  const auto* pixels = owner.last_frame_pixels();
  if (!pixels || !pixels->valid()) return false;
  LinearPixelCheck check{*pixels, "compute.recovery"};
  return pass->dispatches() == previous + 1 && bins(check, *pass, extra ? 36 : 4) &&
         (extra ? extra->dispatches() == other + 1 && bins(check, *extra, 4)
                : check.match(48, 32, {0, 0, 255, 255}, 1));
}

bool same(const RendererFramePixels* actual, const RendererFramePixels& expected) {
  return actual && actual->valid() && actual->width == expected.width && actual->height == expected.height &&
         actual->encoding == expected.encoding && actual->rgba8 == expected.rgba8;
}

// A different snapshot overwrites A's host-visible bytes before acquisition.
// On failure the device survives, but neither identity can justify skipping
// the next upload. The caller immediately repeats A and verifies every bit.
bool abandon(Renderer& owner, VulkanRecoveryHooks& hooks, const ComputePass::Handle& a) {
  const auto baseline = *owner.last_frame_pixels();
  const auto generation = owner.backend_info().device_generation;
  const std::vector<std::uint32_t> zero(a->input.size());
  auto b = ComputePass::create({a->width, a->height, a->program, zero, a->output_count, a->user});
  auto frame = wait_for_test_frame(owner);
  if (!b || !frame || !(*frame)->request_pixel_capture()) return false;
  std::weak_ptr<const ComputePass> pending = *b;
  draw(**frame, *b, {});
  hooks.arm(VulkanLossSite::acquire, VK_TIMEOUT);
  const auto result = (*frame)->present();
  if (result || result.error().code != ErrorCode::frame_acquisition_failed ||
      !hooks.observation().injected || (*b)->dispatches() || a->dispatches() != 1) return false;
  b->reset();
  frame->reset();
  return pending.expired() && same(owner.last_frame_pixels(), baseline) &&
         owner.backend_info().device_generation == generation;
}

bool recreated(const VulkanRecoveryObservation& o) {
  return o.reliable && o.injected && o.safely_quiesced && o.device_attempts == 2 && o.devices_created == 2 &&
         o.devices_destroyed == 1 && o.live_devices == 1 && o.instances_created == 1 && !o.instances_destroyed &&
         o.surfaces_created == 1 && !o.surfaces_destroyed && o.initial_physical && o.latest_physical == o.initial_physical;
}
} // namespace

bool recovery(cgpui::RendererBackend expected, const cgpui::ComputeProgram::Handle& count) {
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

  const auto pass = histogram(count, 65, 5);
  const auto extra = histogram(count, 129, 11);
  if (!pass || !extra || !capture(owner, pass)) return fail("initial dispatch");
  if (hooks && !abandon(owner, *hooks, pass)) return fail("unsubmitted replacement");
  if (!capture(owner, pass) || !owner.last_frame_diagnostic_snapshot()) return fail("repeat dispatch");
  const auto baseline = *owner.last_frame_pixels();
  const auto history = *owner.last_frame_diagnostic_snapshot();

  // Neither the warm target nor a new one may publish an unsubmitted dispatch.
  auto loss = wait_for_test_frame(owner);
  if (!loss || !(*loss)->request_pixel_capture()) return fail("pre-loss frame");
  draw(**loss, pass, extra);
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
  if (pass->dispatches() != 2 || extra->dispatches() ||
      !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history)) return fail("unsubmitted work published");

  // Retry the changed composition first to rule out replaying the old capture.
  if (!capture(owner, pass, extra) || !capture(owner, pass) || extra->dispatches() != 1 ||
      !same(owner.last_frame_pixels(), baseline) || owner.backend_info().device_generation != after.device_generation ||
      (!hooks && !dx12_recovered_native_device_clean(after))) return fail("rebuild, redispatch or debug check");
  std::cout << "S4 recovery mode=" << (hooks ? "simulated-vulkan-submit-loss" : "dx12-test-device-removal")
            << " adapter=" << after.adapter_name << " generation=" << before.device_generation << "->"
            << after.device_generation << " dispatches=" << pass->dispatches() << "+" << extra->dispatches() << '\n';
  return true;
}

} // namespace lab::compute

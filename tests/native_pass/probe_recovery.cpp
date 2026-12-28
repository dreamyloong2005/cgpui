#include "probe.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/native_probe_surface.hpp"
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../renderer/vulkan_device_recovery_hooks_test_support.hpp"

#include <iostream>
#include <optional>

namespace lab::native {
namespace {
using namespace cgpui;
using namespace cgpui_test;

bool fail(const char* reason) {
  std::cerr << "S6 recovery: " << reason << '\n';
  return false;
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

bool recovery(cgpui::RendererBackend expected) {
  using namespace cgpui;
  using namespace cgpui_test;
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

  const auto old = make(expected, 0);
  const auto jobs = std::span{&old, 1};
  if (!old.pass || !submit(owner, jobs, true, 1, true) || !owner.last_frame_diagnostic_snapshot())
    return fail("initial frame");
  const auto baseline = *owner.last_frame_pixels();
  const auto history = *owner.last_frame_diagnostic_snapshot();
  ++old.state->phase;
  if (hooks) {
    // Acquisition precedes callback recording. No callback can run when it fails.
    auto pending = wait_for_test_frame(owner);
    if (!pending || !(*pending)->request_pixel_capture() || !compose(**pending, jobs, false))
      return fail("pending frame");
    hooks->arm(VulkanLossSite::acquire, VK_TIMEOUT);
    const auto result = (*pending)->present();
    if (result || result.error().code != ErrorCode::frame_acquisition_failed || !hooks->observation().injected ||
        old.state->calls != 1 || old.pass->expired() || !same(owner.last_frame_pixels(), baseline) ||
        owner.backend_info().device_generation != before.device_generation) return fail("acquire timeout");
  }

  auto loss = wait_for_test_frame(owner);
  if (!loss || !(*loss)->request_pixel_capture() || !compose(**loss, jobs, false)) return fail("pre-loss frame");
  if (hooks) hooks->arm(VulkanLossSite::submit);
  else if (!dx12_remove_native_device(before)) return fail("test device removal");
  const auto result = (*loss)->present();
  if (result || result.error().code != ErrorCode::frame_retry_required) return fail("expected retry");
  loss->reset();
  const auto after = owner.backend_info();
  if (!native_probe::same_device(before, after) || after.device_generation != before.device_generation + 1)
    return fail("device identity or generation");
  // A callback records commands; it does not prove successful queue submission.
  if (hooks ? !recreated(hooks->observation()) || !same(owner.last_frame_pixels(), baseline) || old.state->calls != 2
            : owner.last_frame_pixels() != nullptr) return fail("device cycle or capture history");
  if (!old.state->valid || !old.pass->expired() || !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history) ||
      !reject(owner, jobs, "recovered-device")) return fail("stale pass accepted or diagnostics changed");

  const auto fresh = make(expected, 1);
  const auto retry = std::span{&fresh, 1};
  if (!fresh.pass || !submit(owner, retry, true, 1, true) || same(owner.last_frame_pixels(), baseline))
    return fail("replacement callback");
  fresh.state->phase = 0;
  if (!submit(owner, retry, true) || !same(owner.last_frame_pixels(), baseline) || fresh.state->calls != 2 ||
      !old.pass->expired() || owner.backend_info().device_generation != after.device_generation ||
      (!hooks && !dx12_recovered_native_device_clean(after))) return fail("recovered content or debug check");
  std::cout << "S6 recovery mode=" << (hooks ? "simulated-vulkan-submit-loss" : "dx12-test-device-removal")
            << " adapter=" << after.adapter_name << " generation=" << before.device_generation << "->"
            << after.device_generation << " expired=1 replacement_callbacks=" << fresh.state->calls << '\n';
  return true;
}

} // namespace lab::native

#include "probe.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/native_probe_surface.hpp"
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../renderer/vulkan_device_recovery_hooks_test_support.hpp"

#include <iostream>
#include <optional>

namespace lab::external {
namespace {
using namespace cgpui;
using namespace cgpui_test;

bool fail(const char* reason) {
  std::cerr << "External image recovery: " << reason << '\n';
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

bool counts(const Source& source, unsigned polls, unsigned created, unsigned retired, unsigned recorded) {
  const auto& c = *source.counts;
  if (!c.errors && c.polls == polls && c.created == created && c.retired == retired &&
      c.recorded == recorded) return true;
  std::cerr << "polls=" << c.polls << " created=" << c.created << " retired=" << c.retired
            << " recorded=" << c.recorded << " errors=" << c.errors << '\n';
  return false;
}

void draw(RenderFrame& frame, const NativePass::Handle& cached, const NativePass::Handle& next) {
  frame.clear({0, 0, 1, 1});
  auto tile = [&](const NativePass::Handle& pass, float x) {
    frame.draw_image({.bounds = {{x, 8}, {32, 24}},
        .asset = {.id = {77}, .logical_size = {32, 24}, .pixel_width = 32, .pixel_height = 24},
        .sampling = ImageSamplingMode::nearest, .native_pass = pass});
  };
  tile(cached, 8);
  tile(next, 48);
}
} // namespace

bool recover(cgpui::RendererBackend expected) {
  using namespace cgpui;
  using namespace cgpui_test;
  if (expected != RendererBackend::dx12 && expected != RendererBackend::vulkan) return fail("unknown backend");
  Dx12RecoveryDeadline deadline;
  Dx12Window window;
  if (!deadline.done || !window.hwnd || !MoveWindow(window.hwnd, 0, 0, 448, 288, FALSE))
    return fail("test window unavailable");
  auto desc = window.descriptor();
  desc.framebuffer_size = {448, 288};
  std::optional<VulkanRecoveryHooks> hooks;
  if (expected == RendererBackend::vulkan && !hooks.emplace().installed()) return fail("Vulkan hooks unavailable");
  auto renderer = hooks ? create_vulkan_renderer(desc) : create_dx12_renderer(desc);
  if (!renderer) return fail(renderer.error().message.c_str());
  auto& owner = **renderer;
  const auto before = owner.backend_info();
  if (before.backend != expected || before.software_adapter || !before.fallback_reason.empty())
    return fail("expected the requested hardware backend");

  Scenario scene{owner};
  auto source = std::make_shared<Source>();
  source->publish(32, 24, 5);
  source->save_next = true;
  const auto pass = stream(expected, source);
  if (!pass || !scene.show(pass, 5) || !counts(*source, 1, 1, 0, 1) || source->saved.expired() ||
      !source->completion || pass->expired() || !owner.last_frame_diagnostic_snapshot()) return fail("baseline cache");
  const auto baseline = *owner.last_frame_pixels();
  const auto history = *owner.last_frame_diagnostic_snapshot();
  // The successful capture proves completion. Request this exact publication
  // alongside a new inline upload, so neither poll can evict the tested cache.
  source->completion->store(true, std::memory_order_release);
  source->reuse = true;
  auto update = std::make_shared<Source>();
  update->publish(32, 24, 9);
  const auto next = stream(expected, update);
  if (!next) return fail("second stream");
  if (hooks) {
    update->save_next = true;
    auto pending = wait_for_test_frame(owner);
    if (!pending || !(*pending)->request_pixel_capture()) return fail("pre-timeout frame");
    draw(**pending, pass, next);
    hooks->arm(VulkanLossSite::acquire, VK_TIMEOUT);
    const auto result = (*pending)->present();
    if (result || result.error().code != ErrorCode::frame_acquisition_failed || !hooks->observation().injected ||
        !counts(*source, 2, 1, 0, 1) || !counts(*update, 1, 1, 1, 0) ||
        source->saved.expired() || !update->saved.expired() ||
        pass->expired() || next->expired() || !same(owner.last_frame_pixels(), baseline) ||
        owner.backend_info().device_generation != before.device_generation) return fail("abandoned import");
  }
  auto loss = wait_for_test_frame(owner);
  if (!loss || !(*loss)->request_pixel_capture()) return fail("pre-loss frame");
  draw(**loss, pass, next);
  if (hooks) hooks->arm(VulkanLossSite::submit);
  else if (!dx12_remove_native_device(before)) return fail("test device removal");
  const auto result = (*loss)->present();
  if (result || result.error().code != ErrorCode::frame_retry_required) return fail("expected retry");
  loss->reset();
  const auto after = owner.backend_info();
  if (!native_probe::same_device(before, after) || after.device_generation != before.device_generation + 1)
    return fail("device identity or generation");
  // Vulkan records the upload but never submits. DX12 detects removal before polling.
  if (hooks ? !recreated(hooks->observation()) || !same(owner.last_frame_pixels(), baseline) ||
              !counts(*update, 2, 2, 2, 1) || !next->expired()
            : owner.last_frame_pixels() != nullptr || !counts(*update, 0, 0, 0, 0)) return fail("device cycle");
  if (!source->saved.expired() || !pass->expired() || !counts(*source, hooks ? 3 : 1, 1, 1, 1) ||
      !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history)) return fail("old cache or diagnostics");
  if (!scene.reject(pass, "expired") || !counts(*source, hooks ? 3 : 1, 1, 1, 1))
    return fail("expired provider polled or accepted");

  const auto fresh = stream(expected, update);
  if (!fresh || !scene.show(fresh, 9) || same(owner.last_frame_pixels(), baseline)) return fail("replacement frame");
  update->publish(32, 24, 5);
  if (!scene.show(fresh, 5) || !same(owner.last_frame_pixels(), baseline) || !pass->expired() ||
      owner.backend_info().device_generation != after.device_generation ||
      (!hooks && !dx12_recovered_native_device_clean(after))) return fail("restored pixels or debug check");
  renderer->reset();
  const unsigned created = hooks ? 4 : 2;
  if (!fresh->expired() || !counts(*update, created, created, created, hooks ? 3 : 2))
    return fail("replacement lease retirement");
  std::cout << "External image recovery mode=" << (hooks ? "simulated-vulkan-submit-loss" : "dx12-test-device-removal")
            << " adapter=" << after.adapter_name << " generation=" << before.device_generation << "->"
            << after.device_generation << " expired=1 retired=" << created + 1 << '\n';
  return true;
}

} // namespace lab::external

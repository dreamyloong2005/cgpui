#include "recovery.hpp"
#include "cgpui/renderer/mesh_pass.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../renderer/vulkan_device_recovery_hooks_test_support.hpp"

#include <iostream>
#include <optional>

namespace lab::meshes {
namespace {
using namespace cgpui;
using namespace cgpui_test;

bool fail(const char* reason) {
  std::cerr << "S3 recovery: " << reason << '\n';
  return false;
}

MeshPass::Handle triangles(const MeshProgram::Handle& tint, std::uint32_t size) {
  // Near red first, then green behind it. A missing depth attachment,
  // wrong parameter binding or stale vertex data changes the center.
  constexpr float vertices[]{
      -1,-1,.2F, 1,0,0,1,   1,-1,.2F, 1,0,0,1,   0,1,.2F, 1,0,0,1,
      -1,-1,.8F, 0,1,0,1,   1,-1,.8F, 0,1,0,1,   0,1,.8F, 0,1,0,1};
  constexpr std::uint32_t indices[]{0, 1, 2, 3, 4, 5};
  constexpr MeshRange ranges[]{{0, 3}, {3, 3}};
  return MeshPass::create({.width = size, .height = size, .program = tint,
      .vertices = vertices, .indices = indices, .ranges = ranges,
      .clear = {0, 0, 1, 1}, .params = {0, 0, 0, 0, .5F, 1, 1, 1}}).value_or(nullptr);
}

ImageDraw tile(const MeshPass::Handle& mesh, float x) {
  return {.bounds = {{x, 20}, {24, 24}},
          .asset = {.id = {77}, .logical_size = {24, 24},
                    .pixel_width = mesh->width, .pixel_height = mesh->height},
          .sampling = ImageSamplingMode::nearest, .mesh = mesh};
}

bool capture(Renderer& owner, const MeshPass::Handle& mesh, bool right,
             std::uint64_t renders, std::uint64_t reuses) {
  const unsigned x = right ? 36 : 4;
  auto frame = wait_for_test_frame(owner);
  if (!frame || !(*frame)->request_pixel_capture()) return false;
  (*frame)->clear({0, 0, 0, 1});
  (*frame)->draw_image(tile(mesh, static_cast<float>(x)));
  if (auto ok = (*frame)->present(); !ok) return fail(ok.error().message.c_str());
  const auto* pixels = owner.last_frame_pixels();
  if (!pixels || !pixels->valid()) return false;
  LinearPixelCheck check{*pixels, "mesh.recovery"};
  return check.match(x + 12, 32, {128, 0, 0, 255}, 1) &&
         check.match(x + 2, 22, {0, 0, 255, 255}, 1) &&
         check.match(right ? 16 : 48, 32, {0, 0, 0, 255}, 1) &&
         mesh->renders() == renders && mesh->reuses() == reuses;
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

bool recovery(cgpui::RendererBackend expected, const cgpui::MeshProgram::Handle& tint) {
  using namespace cgpui;
  using namespace cgpui_test;
  if (expected != RendererBackend::dx12 && expected != RendererBackend::vulkan) return fail("unknown backend");
  Dx12RecoveryDeadline deadline;
  Dx12Window window; // Hidden 64x64 HWND shared by both named factory paths.
  if (!deadline.done || !window.hwnd) return fail("test window unavailable");
  std::optional<VulkanRecoveryHooks> hooks;
  if (expected == RendererBackend::vulkan && !hooks.emplace().installed()) return fail("Vulkan hooks unavailable");
  auto renderer = hooks ? create_vulkan_renderer(window.descriptor()) : create_dx12_renderer(window.descriptor());
  if (!renderer) return fail(renderer.error().message.c_str());
  auto& owner = **renderer;
  const auto before = owner.backend_info();
  if (before.backend != expected || before.software_adapter || !before.fallback_reason.empty())
    return fail("expected the requested hardware backend");

  const auto mesh = triangles(tint, 24);
  const auto extra = triangles(tint, 32);
  if (!mesh || !extra || !capture(owner, mesh, false, 1, 0) || !capture(owner, mesh, false, 1, 1) ||
      !owner.last_frame_diagnostic_snapshot()) return fail("baseline or warm reuse");
  const auto baseline = *owner.last_frame_pixels();
  const auto history = *owner.last_frame_diagnostic_snapshot();

  // The interrupted frame must publish neither a reuse nor a new output.
  auto loss = wait_for_test_frame(owner);
  if (!loss || !(*loss)->request_pixel_capture()) return fail("pre-loss frame");
  (*loss)->clear({0, 0, 0, 1});
  (*loss)->draw_image(tile(mesh, 4));
  (*loss)->draw_image(tile(extra, 36));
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
  if (mesh->renders() != 1 || mesh->reuses() != 1 || extra->renders() || extra->reuses() ||
      !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history)) return fail("unsubmitted work published");

  // Move the quad first to rule out replaying the old capture, then require
  // a byte-for-byte match after reuse on the new generation.
  if (!capture(owner, mesh, true, 2, 1) || !capture(owner, mesh, false, 2, 2) ||
      !same(owner.last_frame_pixels(), baseline) || owner.backend_info().device_generation != after.device_generation ||
      (!hooks && !dx12_recovered_native_device_clean(after))) return fail("rebuild, reuse or debug check");
  std::cout << "S3 recovery mode=" << (hooks ? "simulated-vulkan-submit-loss" : "dx12-test-device-removal")
            << " adapter=" << after.adapter_name << " generation=" << before.device_generation << "->"
            << after.device_generation << " renders=" << mesh->renders() << " reuses=" << mesh->reuses() << '\n';
  return true;
}

} // namespace lab::meshes

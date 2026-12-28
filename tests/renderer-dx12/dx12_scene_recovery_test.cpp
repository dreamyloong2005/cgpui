#include "../support/frame_wait_test_support.hpp"
#include "dx12_recovery_test_support.hpp"
#include "dx12_diagnostics_support.hpp"
#include "cgpui/renderer/scene_pass.hpp"

using namespace cgpui;
using namespace cgpui_test;

namespace {
Result<ScenePass::Handle> triangles() {
  const auto red = SceneTexture::create(1, 1, {255, 0, 0, 255});
  if (!red) return std::unexpected(red.error());
  const auto vertex = [](float x, float y, float z) {
    return SceneVertex{{x, y, z}, {0, 0, 1}, {1 - z, 1, 1 - z}, {.5f,.5f}, z == 0 ? 1u : 0u};
  };
  // Red in front, then green behind: a missing depth attachment changes the center.
  return ScenePass::create(
      {vertex(-1, -1, 0), vertex(1, -1, 0), vertex(0, 1, 0),
       vertex(-1, -1, 1), vertex(1, -1, 1), vertex(0, 1, 1)},
      {0, 1, 2, 3, 4, 5}, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, .5f, .25f, 0, 0, 0, 1},
      {0, 0, 1, 1}, {*red});
}

bool capture(Renderer& renderer, RenderFrame& frame, const ImageDraw& image) {
  frame.clear({1, 1, 1, 1});
  frame.draw_image(image);
  if (!frame.request_pixel_capture() || !frame.present()) return false;
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  const auto* pixels = renderer.last_frame_pixels();
  if (!diagnostic_work(stats, 1, 1, 1) || stats->submitted_draws.image_count != 1 ||
      stats->upload_bytes.image_byte_count || stats->retained_image_byte_count != 0 ||
      !dx12_pixel(pixels, 3, 3, {255, 255, 255, 255}) ||
      !dx12_pixel(pixels, 10, 10, {0, 0, 255, 255})) return false;
  const auto center = pixels->pixel_rgba8(32, 32);
  return center && (*center)[0] >= 200 && !(*center)[1] && !(*center)[2] && (*center)[3] == 255;
}
} // namespace

int main() {
  Dx12RecoveryDeadline deadline;
  Dx12Window window;
  if (!deadline.done || !window.hwnd) return dx12_fail(1, "scene recovery fixture unavailable");
  auto renderer = create_dx12_renderer(window.descriptor());
  if (!renderer) return dx12_fail(2, renderer.error().message.c_str());
  auto pass = triangles();
  if (!pass) return dx12_fail(3, pass.error().message.c_str());
  const ImageDraw image{.bounds = {{8, 8}, {48, 48}},
      .asset = {.id = {8451}, .logical_size = {48, 48}, .pixel_width = 48, .pixel_height = 48},
      .sampling = ImageSamplingMode::nearest, .scene = *pass};
  auto& owner = **renderer;
  const auto before = owner.backend_info();
  auto cold = wait_for_test_frame(owner);
  if (!cold || !capture(owner, **cold, image) || image.scene->renders() != 1 || image.scene->reuses() ||
      image.scene->texture_uploads() != 1)
    return dx12_fail(4, "cold scene did not render once without a bitmap");
  const auto expected = owner.last_frame_pixels()->rgba8;
  auto warm = wait_for_test_frame(owner);
  if (!warm || !capture(owner, **warm, image) || owner.last_frame_pixels()->rgba8 != expected ||
      image.scene->renders() != 1 || image.scene->reuses() != 1 || image.scene->texture_uploads() != 1)
    return dx12_fail(5, "same-generation scene reuse changed pixels or counters");
  const auto history = *owner.last_frame_diagnostic_snapshot();

  // Keep both finished frames and the CPU pass alive. Inject removal only on
  // the test process's D3D12 device, not on the physical adapter or driver.
  auto pending = wait_for_test_frame(owner);
  if (!pending) return dx12_fail(6, "pre-loss frame unavailable");
  (*pending)->draw_image(image);
  if (!(*pending)->request_pixel_capture() || !dx12_remove_native_device(before))
    return dx12_fail(7, "D3D12 test-device removal failed");
  const auto interrupted = (*pending)->present();
  const auto after = owner.backend_info();
  if (interrupted || interrupted.error().code != ErrorCode::frame_retry_required ||
      after.adapter_luid != before.adapter_luid || after.device_generation != before.device_generation + 1 ||
      owner.last_frame_pixels() || !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history) ||
      image.scene->renders() != 1 || image.scene->reuses() != 1 || image.scene->texture_uploads() != 1)
    return dx12_fail(8, "loss published interrupted work or failed to rebuild the same adapter");
  for (unsigned step = 0; step < 2; ++step) {
    auto next = wait_for_test_frame(owner);
    if (!next || !capture(owner, **next, image) || owner.last_frame_pixels()->rgba8 != expected ||
        owner.backend_info().device_generation != after.device_generation ||
        image.scene->renders() != 2 || image.scene->reuses() != 1 + step || image.scene->texture_uploads() != 2)
      return dx12_fail(9, "new generation must redraw the original pass once, then reuse it");
  }
  if (!dx12_recovered_native_device_clean(after)) return dx12_fail(10, "scene recovery debug errors");
  return 0;
}

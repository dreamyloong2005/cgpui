#include "../support/frame_wait_test_support.hpp"
#include "dx12_recovery_test_support.hpp"
#include "dx12_diagnostics_support.hpp"
#include "dx12_image_retention_test_support.hpp"
#include "cgpui/renderer/image_filter.hpp"

using namespace cgpui;
using namespace cgpui_test;

namespace {
constexpr std::uint64_t id = 8461;

ImageFilter::Handle impulse() {
  std::array<std::uint8_t, 36> rgba{};
  for (unsigned i = 0; i < 9; ++i) rgba[4 * i + 3] = 255;
  rgba[4 * 4] = 255;
  return ImageFilter::create(3, 3, rgba).value_or(nullptr);
}

ImageDraw tile(const ImageFilter::Handle& filter, float y) {
  return {.bounds = {{0, y}, {30, 30}},
          .asset = {.id = {id}, .logical_size = {3, 3}, .pixel_width = 3, .pixel_height = 3},
          .sampling = ImageSamplingMode::nearest, .filter = filter};
}

bool capture(Renderer& renderer, RenderFrame& frame, const ImageFilter::Handle& filter,
             const ImageAsset& bitmap, unsigned upload_bytes) {
  frame.clear({0, 0, 1, 1});
  frame.draw_image(tile(filter, 0));
  frame.draw_image({.bounds = {{32, 0}, {32, 64}}, .asset = describe_image_asset(bitmap)});
  frame.draw_image(tile(filter, 30));
  if (!frame.request_pixel_capture() || !frame.present()) return false;
  const auto* pixels = renderer.last_frame_pixels();
  // A central red impulse in opaque black: both axes must be filtered.
  return diagnostic_work(renderer.last_frame_diagnostic_snapshot(), 3, 3, 3) &&
         retention_sample(renderer, 4, upload_bytes) &&
         dx12_pixel(pixels, 5, 5, {16, 0, 0, 255}) &&
         dx12_pixel(pixels, 15, 5, {32, 0, 0, 255}) &&
         dx12_pixel(pixels, 15, 15, {64, 0, 0, 255}) &&
         dx12_pixel(pixels, 15, 45, {64, 0, 0, 255}) &&
         dx12_pixel(pixels, 48, 32, {0, 255, 0, 255});
}

bool reject_before_mutation(Renderer& renderer, const ImageFilter::Handle& filter) {
  auto frame = wait_for_test_frame(renderer);
  if (!frame) return false;
  (*frame)->invalidate_image({id});
  (*frame)->upload_image(retention_image(id, {255, 0, 0, 255}));
  (*frame)->draw_image(tile(filter, 0));
  for (unsigned i = 0; i < 4; ++i) {
    const auto other = impulse(); // Equal bytes, distinct immutable handles.
    if (!other) return false;
    (*frame)->draw_image(tile(other, 0));
  }
  const auto result = (*frame)->present();
  return !result && result.error().code == ErrorCode::invalid_argument && result.error().message.contains("budget");
}
} // namespace

int main() {
  Dx12RecoveryDeadline deadline;
  Dx12Window window;
  if (!deadline.done || !window.hwnd) return dx12_fail(1, "filter recovery fixture unavailable");
  auto renderer = create_dx12_renderer(window.descriptor());
  if (!renderer) return dx12_fail(2, renderer.error().message.c_str());
  auto& owner = **renderer;
  const auto before = owner.backend_info();
  const auto filter = impulse();
  const auto bitmap = retention_image(id, {0, 255, 0, 255});
  auto cold = wait_for_test_frame(owner);
  if (!cold || !filter) return dx12_fail(3, "filter setup failed");
  (*cold)->upload_image(bitmap);
  if (!capture(owner, **cold, filter, bitmap, 4) || filter->renders() != 1)
    return dx12_fail(4, "filter and bitmap sharing one ID were not independent");
  const auto expected = owner.last_frame_pixels()->rgba8;
  const auto initial = *owner.last_frame_diagnostic_snapshot();
  if (!reject_before_mutation(owner, filter) || filter->renders() != 1 ||
      !diagnostic_same(owner.last_frame_diagnostic_snapshot(), initial))
    return dx12_fail(5, "over-budget filter frame published work");
  auto warm = wait_for_test_frame(owner);
  if (!warm || !capture(owner, **warm, filter, bitmap, 0) || owner.last_frame_pixels()->rgba8 != expected ||
      owner.backend_info().device_generation != before.device_generation)
    return dx12_fail(6, "budget rejection changed bitmap, reuploaded it or rebuilt the renderer");
  const auto history = *owner.last_frame_diagnostic_snapshot();
  const auto rendered = filter->renders();

  // Keep the old frames alive. Remove only this process's test D3D12 device.
  auto pending = wait_for_test_frame(owner);
  if (!pending) return dx12_fail(7, "filter pre-loss frame unavailable");
  (*pending)->draw_image(tile(filter, 0));
  if (!(*pending)->request_pixel_capture() || !dx12_remove_native_device(before))
    return dx12_fail(8, "filter test-device removal failed");
  const auto result = (*pending)->present();
  const auto after = owner.backend_info();
  if (result || result.error().code != ErrorCode::frame_retry_required ||
      after.adapter_luid != before.adapter_luid || after.device_generation != before.device_generation + 1 ||
      owner.last_frame_pixels() || !diagnostic_same(owner.last_frame_diagnostic_snapshot(), history) ||
      filter->renders() != rendered)
    return dx12_fail(9, "loss published an interrupted filter or failed to recover the same adapter");
  auto next = wait_for_test_frame(owner);
  if (!next || !capture(owner, **next, filter, bitmap, 4) || owner.last_frame_pixels()->rgba8 != expected ||
      filter->renders() != rendered + 1 || owner.backend_info().device_generation != after.device_generation ||
      !dx12_recovered_native_device_clean(after))
    return dx12_fail(10, "filter or retained same-ID bitmap was not reconstructed correctly");
  return 0;
}

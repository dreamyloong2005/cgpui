#include "vulkan_device_recovery_scene_test_support.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/renderer/scene_pass.hpp"

namespace {
using namespace cgpui;
using namespace cgpui_test;

// A transparent blue neighbor must darken red, not turn the sample purple.
ImageDraw tile(const ImageFilter::Handle& filter, float x) {
  return {.bounds = {{x, 20}, {24, 24}},
          .asset = {.id = {77}, .logical_size = {24, 24}, .pixel_width = 2, .pixel_height = 1},
          .sampling = ImageSamplingMode::nearest, .filter = filter};
}

bool capture(Renderer& renderer, const ImageFilter::Handle& filter, bool right) {
  auto frame = begin_pixel_capture(renderer);
  if (!frame) return false;
  const unsigned x = right ? 36 : 4;
  (*frame)->clear({0, 0, 0, 1});
  (*frame)->draw_image(tile(filter, static_cast<float>(x)));
  if (!pixel_test_ok((*frame)->present(), "S2 recovery present")) return false;
  const auto* pixels = renderer.last_frame_pixels();
  if (!pixels || !pixels->valid()) return false;
  const auto left = pixels->pixel_rgba8(x + 4, 32);
  const auto edge = pixels->pixel_rgba8(x + 18, 32);
  return left && edge && (*left)[0] > (*edge)[0] && (*edge)[0] > 0 &&
         (*left)[2] <= 1 && (*edge)[2] <= 1 &&
         pixel_near(*pixels, right ? 16 : 48, 32, {0, 0, 0, 255});
}

// The scene budget is checked after S2 preparation. The device may retain
// native slots, but not a strong pin on an abandoned frame's CPU pixels.
bool abandoned(Renderer& renderer) {
  const auto scene = ScenePass::create({{{-1,-1,.5F}, {0,0,1}, {1,0,0}},
                                        {{1,-1,.5F}, {0,0,1}, {1,0,0}},
                                        {{0,1,.5F}, {0,0,1}, {1,0,0}}},
      {0,1,2}, {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, {0,0,1,1});
  auto filter = ImageFilter::create(2, 1, std::array<std::uint8_t, 8>{0,255,0,255, 0,255,0,255});
  auto frame = begin_pixel_capture(renderer);
  if (!scene || !filter || !frame) return false;
  std::weak_ptr<const ImageFilter> pending = *filter;
  (*frame)->draw_image(tile(*filter, 4));
  auto mixed = tile(*filter, 36);
  mixed.scene = *scene;
  mixed.filter.reset();
  mixed.asset.pixel_height = 16;
  for (unsigned i = 0; i < 9; ++i) {
    mixed.asset.pixel_width = 16 + i;
    (*frame)->draw_image(mixed);
  }
  const auto result = (*frame)->present();
  if (result || result.error().code != ErrorCode::invalid_argument ||
      !result.error().message.contains("scene target budget") || (*filter)->renders() || (*scene)->renders())
    return false;
  filter->reset();
  frame->reset();
  return pending.expired();
}
} // namespace

int main() {
  VulkanRecoveryDeadline deadline;
  VulkanRecoveryHooks hooks;
  RendererPixelTestWindow window(L"CGPUIVulkanFilterRecovery", L"S2 Vulkan simulated submit loss");
  if (!deadline.valid() || !hooks.installed() || !window.valid()) return recovery_fail(1, "fixture unavailable");
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.framebuffer_size(), .scale = {1}});
  if (!renderer) return recovery_fail(2, "Vulkan factory failed");
  auto& owner = **renderer;
  const auto filter = ImageFilter::create(2, 1, std::array<std::uint8_t, 8>{255,0,0,255, 0,0,255,0});
  if (!filter || !capture(owner, *filter, false) || (*filter)->renders() != 1)
    return recovery_fail(3, "S2 baseline failed");
  const auto baseline = *owner.last_frame_pixels();
  const auto before = owner.backend_info();
  if (!abandoned(owner) || !recovery_same_pixels(owner.last_frame_pixels(), baseline))
    return recovery_fail(8, "S2 rejected mixed frame pinned its source or changed the baseline");
  auto loss = begin_pixel_capture(owner);
  if (!loss) return recovery_fail(4, "S2 loss frame unavailable");
  (*loss)->clear({0, 0, 0, 1});
  (*loss)->draw_image(tile(*filter, 36));
  hooks.arm(VulkanLossSite::submit);
  if (!recovery_retry((*loss)->present())) return recovery_fail(5, "S2 loss did not request retry");
  loss->reset();
  const auto after = owner.backend_info();
  if (!recovery_native_cycle(before, after, hooks.observation()) || (*filter)->renders() != 1 ||
      !recovery_same_pixels(owner.last_frame_pixels(), baseline))
    return recovery_fail(6, "S2 unsubmitted work published or generation mismatch");
  if (!capture(owner, *filter, true) || (*filter)->renders() != 2 ||
      !capture(owner, *filter, false) || (*filter)->renders() != 3 ||
      !recovery_same_pixels(owner.last_frame_pixels(), baseline) ||
      owner.backend_info().device_generation != after.device_generation)
    return recovery_fail(7, "S2 failed to rebuild source, targets and pipeline");
  return 0;
}

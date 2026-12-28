#include "vulkan_device_recovery_scene_test_support.hpp"
#include "cgpui/renderer/scene_pass.hpp"

using namespace cgpui;
using namespace cgpui_test;
namespace {
ImageDraw target(const ScenePass::Handle& scene, unsigned x, unsigned extent = 24) {
  return {.bounds = {{static_cast<float>(x), 20}, {24, 24}},
          .asset = {.id = {77}, .logical_size = {24, 24}, .pixel_width = extent, .pixel_height = extent},
          .sampling = ImageSamplingMode::nearest, .scene = scene};
}

bool capture(Renderer& renderer, const ScenePass::Handle& scene, bool right,
             std::uint64_t renders, std::uint64_t reuses) {
  auto frame = begin_pixel_capture(renderer);
  if (!frame) return false;
  const unsigned x = right ? 36 : 4;
  (*frame)->clear({0, 0, 0, 1});
  (*frame)->draw_image(target(scene, x));
  if (!pixel_test_ok((*frame)->present(), "scene recovery present")) return false;
  const auto* pixels = renderer.last_frame_pixels();
  if (!pixels || !pixels->valid() || pixels->width != 64 || pixels->height != 64) return false;
  const auto center = pixels->pixel_rgba8(x + 12, 32);
  const auto* sample = renderer.last_frame_diagnostic_snapshot();
  return center && (*center)[0] >= 200 && (*center)[1] <= 2 && (*center)[2] <= 2 && (*center)[3] == 255 &&
         pixel_near(*pixels, x + 2, 22, {0, 0, 255, 255}) &&
         pixel_near(*pixels, right ? 16 : 48, 32, {0, 0, 0, 255}) &&
         scene->renders() == renders && scene->reuses() == reuses && scene->texture_uploads() == renders &&
         sample && sample->submitted_draws.image_count == 1 && sample->dropped_resources.empty() &&
         sample->upload_bytes.image_byte_count == 0 &&
         sample->retained_image_byte_count == std::optional<std::size_t>{0};
}
} // namespace

int main() {
  VulkanRecoveryDeadline deadline;
  VulkanRecoveryHooks hooks;
  RendererPixelTestWindow window(L"CGPUIVulkanSceneRecovery", L"Vulkan offscreen scene simulated loss");
  if (!deadline.valid() || !hooks.installed() || !window.valid()) return recovery_fail(1, "fixture unavailable");
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.framebuffer_size(), .scale = {1}});
  if (!renderer) return recovery_fail(2, "Vulkan factory failed");

  // Both triangles cover the same samples. The nearer red one must still win
  // after the depth attachment and pipeline have been rebuilt.
  const auto red = SceneTexture::create(1, 1, {255, 0, 0, 255});
  if (!red) return recovery_fail(3, "scene texture creation failed");
  const auto vertex = [](float x, float y, bool near_plane) {
    return SceneVertex{{x, y, near_plane ? 0.2F : 0.8F}, {0, 0, 1},
                       {near_plane ? 1.F : 0.F, 1, near_plane ? 1.F : 0.F},
                       {.5f,.5f}, near_plane ? 1u : 0u};
  };
  auto scene = ScenePass::create({vertex(-1, -1, true), vertex(1, -1, true), vertex(0, 1, true),
                                  vertex(-1, -1, false), vertex(1, -1, false), vertex(0, 1, false)},
      {0, 1, 2, 3, 4, 5}, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, {0, 0, 1, 1}, {*red});
  if (!scene || !capture(**renderer, *scene, false, 1, 0) || !capture(**renderer, *scene, false, 1, 1))
    return recovery_fail(3, "baseline scene or warm reuse failed");
  const auto baseline = *(*renderer)->last_frame_pixels();
  const auto before = (*renderer)->backend_info();

  // A submit failure must publish neither the planned reuse nor a new extent.
  auto loss = begin_pixel_capture(**renderer);
  if (!loss) return recovery_fail(4, "loss frame unavailable");
  (*loss)->clear({0, 0, 0, 1});
  (*loss)->draw_image(target(*scene, 4));
  (*loss)->draw_image(target(*scene, 36, 32));
  hooks.arm(VulkanLossSite::submit);
  if (!recovery_retry((*loss)->present())) return recovery_fail(5, "submit did not return a typed retry");
  loss->reset();
  const auto after = (*renderer)->backend_info();
  if (!recovery_native_cycle(before, after, hooks.observation()))
    return recovery_fail(6, "device generation or native lifetime mismatch");
  if ((*scene)->renders() != 1 || (*scene)->reuses() != 1 || (*scene)->texture_uploads() != 1 ||
      !recovery_same_pixels((*renderer)->last_frame_pixels(), baseline))
    return recovery_fail(7, "unsubmitted work changed scene counters or captured pixels");

  // Keep the original pass and target size. Move only the UI quad to rule
  // out accidentally reading the previous device's capture history.
  if (!capture(**renderer, *scene, true, 2, 1)) return recovery_fail(8, "new device did not redraw scene");
  if (!capture(**renderer, *scene, false, 2, 2) ||
      !recovery_same_pixels((*renderer)->last_frame_pixels(), baseline) ||
      (*renderer)->backend_info().device_generation != after.device_generation)
    return recovery_fail(9, "recovered target was not reusable on the same generation");
  return 0;
}

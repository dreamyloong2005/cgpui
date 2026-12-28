// Explicit desktop probe. Capture the renderer's pixels, not the desktop.
#include "atlas_sequence.hpp"
#include "target_frame.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/renderer/scene_pass.hpp"

#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using Pass = ScenePass::Handle;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

constexpr ScenePass::Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
ImageDraw target(const Pass& pass, float x, unsigned width, unsigned height = 24) {
  return {.bounds = {{x, 0}, {24, 24}},
          .asset = {.id = {77}, .logical_size = {24, 24}, .pixel_width = width, .pixel_height = height},
          .sampling = ImageSamplingMode::nearest, .scene = pass};
}

bool submit(Renderer& renderer, auto draw, bool reject = false) {
  auto frame = lab::scene3d::probe::begin_target_frame(renderer, true);
  CHECK(frame);
  (*frame)->clear({0, 0, 0, 1});
  draw(**frame);
  const auto result = (*frame)->present(); // Never retry a failed Present.
  if (reject) {
    CHECK(!result);
    std::cout << "rejected: " << result.error().message << '\n';
    CHECK(result.error().code == ErrorCode::invalid_argument);
    CHECK(result.error().message.find("budget") != std::string::npos);
  } else CHECK(ok(result));
  CHECK(renderer.last_frame_pixels() && renderer.last_frame_pixels()->valid());
  return true;
}

bool primary(const RendererFramePixels& pixels, unsigned x, unsigned y, unsigned channel) {
  const auto p = pixels.pixel_rgba8(x, y);
  CHECK(p && (*p)[3] == 255 && (*p)[channel] >= 200 &&
        (*p)[(channel + 1) % 3] <= 2 && (*p)[(channel + 2) % 3] <= 2);
  return true;
}

bool mixed(Renderer& renderer, const Pass& scene, const Pass& shifted, bool upload, unsigned scale = 1) {
  const ImageAsset green{.id = {77}, .logical_size = {1, 1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0, 255, 0, 255}}};
  CHECK(submit(renderer, [&](RenderFrame& frame) {
    if (upload) frame.upload_image(green);
    frame.draw_image(target(scene, 24, 24));
    frame.draw_image({.bounds = {{0, 0}, {24, 24}}, .asset = describe_image_asset(green)});
    auto duplicate = target(scene, 48, 24);
    duplicate.asset.id = {78}; // Same scene and extent, different UI image ID.
    frame.draw_image(duplicate);
    frame.draw_image(target(scene, 72, 32));
    frame.draw_image(target(shifted, 96, 24)); // Same ID and extent, different snapshot.
  }));
  const auto& pixels = *renderer.last_frame_pixels();
  CHECK(primary(pixels, 12 * scale, 12 * scale, 1));
  for (const auto x : {36u, 60u, 84u}) CHECK(primary(pixels, x * scale, 12 * scale, 0));
  CHECK(primary(pixels, 108 * scale, 12 * scale, 2));
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == 5 && stats->dropped_resources.empty());
  CHECK(stats->upload_bytes.image_byte_count == (upload ? 4u : 0u));
  return true;
}

bool limits(Renderer& renderer, const Pass& scene) {
  const auto draw = [&](RenderFrame& frame, bool overflow) {
    for (unsigned i = 0; i < 8; ++i) frame.draw_image(target(scene, 24.f * i, 40 + i));
    frame.draw_image(target(scene, 192, 40)); // A duplicate does not consume the ninth slot.
    auto ninth = target(scene, 216, 48);
    if (!overflow) ninth.clip_rect = Rect{{-100, -100}, {1, 1}};
    frame.draw_image(ninth);
  };
  const auto full = [&](RenderFrame& frame) { draw(frame, false); };
  const auto renders = scene->renders(), reuses = scene->reuses();
  CHECK(submit(renderer, full));
  CHECK(scene->renders() == renders + 8 && scene->reuses() == reuses);
  for (unsigned i = 0; i <= 8; ++i) CHECK(primary(*renderer.last_frame_pixels(), 12 + 24 * i, 12, 0));
  const auto previous = *renderer.last_frame_pixels();
  for (unsigned step = 0; step < 2; ++step) {
    CHECK(submit(renderer, [&](RenderFrame& frame) {
      // A rejected scene budget must not consume the bitmap from mixed().
      frame.invalidate_image({77});
      if (!step) return draw(frame, true);
      frame.draw_image(target(scene, 0, 4096, 4096));
      frame.draw_image(target(scene, 24, 1, 1)); // 16 Mi pixels plus one.
    }, true));
    CHECK(renderer.last_frame_pixels()->rgba8 == previous.rgba8);
    CHECK(scene->renders() == renders + 8 && scene->reuses() == reuses + step * 8);
    CHECK(submit(renderer, full));
    CHECK(renderer.last_frame_pixels()->rgba8 == previous.rgba8);
    CHECK(scene->renders() == renders + 8 && scene->reuses() == reuses + (step + 1) * 8);
  }
  return true;
}

bool probe(Renderer& renderer, Size size) {
  const auto generation = renderer.backend_info().device_generation;
  auto vertex = [](float x, float y) { return SceneVertex{{x, y, .5f}, {0, 0, 1}, {1, 0, 0}}; };
  auto pass = ScenePass::create({vertex(-1, -1), vertex(1, -1), vertex(0, 1)}, {0, 1, 2},
                                identity, {0, 0, 1, 1});
  CHECK(ok(pass));
  auto camera = identity;
  camera[3] = 3; // Project the entire triangle outside clip space.
  auto moved = (*pass)->with_camera(camera);
  CHECK(ok(moved));
  for (unsigned i = 0; i < 2; ++i) {
    CHECK(mixed(renderer, *pass, *moved, i == 0));
    CHECK((*pass)->renders() == 2 && (*pass)->reuses() == 2 * i);
    CHECK((*moved)->renders() == 1 && (*moved)->reuses() == i);
  }
  CHECK(limits(renderer, *pass));
  CHECK(mixed(renderer, *pass, *moved, false)); // Evicted scene targets, not the ordinary bitmap.
  CHECK((*pass)->renders() == 12 && (*moved)->renders() == 2);
  CHECK(ok(renderer.resize(size, {2})));
  CHECK(mixed(renderer, *pass, *moved, false, 2));
  CHECK(renderer.backend_info().device_generation == generation);
  return true;
}
} // namespace

int main(int argc, char** argv) {
  const std::string_view name = argc == 2 ? argv[1] : "";
  const auto expected = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ? RendererBackend::vulkan :
      name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (expected == RendererBackend::unknown) {
    std::cerr << "Expected lab_scene3d_targets dx12|vulkan|metal\n";
    return 2;
  }
  auto app = create_platform_application();
  if (!ok(app)) return 3;
  PlatformEventCallback listener;
  auto window = (*app)->create_window({.title = "G1 targets", .size = {320, 200}},
      [&](const PlatformEvent& event) { if (listener) listener(event); });
  if (!ok(window)) return 4;
  const auto size = (*window)->state().framebuffer_size;
  auto renderer = create_renderer({.native_surface = (*window)->native_surface(), .framebuffer_size = size, .scale = {1}});
  if (!ok(renderer)) return 5;
  const auto info = (*renderer)->backend_info();
  std::cout << "requested=" << name << " actual=" << int(info.backend) << " adapter=" << info.adapter_name
            << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
  if (info.backend != expected || !info.fallback_reason.empty()) return 6;
  if (!lab::scene3d::texture_probe::run(**app, **renderer, listener)) return 8;
  if (!probe(**renderer, size)) return 7;
  std::cout << "G1 targets: mixed IDs, reuse, eviction, budgets, subsequent frames and scale resize passed\n";
  return 0;
}

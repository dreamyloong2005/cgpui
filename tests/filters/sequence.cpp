#include "sequence.hpp"
#include "comparison.hpp"
#include "reference.hpp"
#include "retirement.hpp"
#include "submission.hpp"
#include "cgpui/renderer/image_filter.hpp"

#include <iostream>

namespace lab::filters {
namespace {
using namespace cgpui;
using Handle = ImageFilter::Handle;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

ImageDraw tile(const Handle& handle, float x) {
  return {.bounds = {{x, 0}, {28, 20}},
          .asset = {.id = {77}, .logical_size = {28, 20},
                    .pixel_width = handle->width, .pixel_height = handle->height},
          .sampling = ImageSamplingMode::nearest, .filter = handle};
}

bool mixed(Renderer& renderer, const Handle& a, const Handle& b, bool upload, unsigned scale,
           bool reverse = false) {
  const ImageAsset bitmap{.id = {77}, .logical_size = {1, 1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0, 255, 0, 255}}};
  CHECK(submit(renderer, [&](RenderFrame& frame) {
    if (upload) frame.upload_image(bitmap);
    frame.draw_rect({.rect = {{32, 0}, {56, 40}}, .color = {1, 1, 1, 1}});
    auto clipped = tile(b, 96); // Different source and kernel with the first tile's identity.
    clipped.clip_rect = Rect{{100, 0}, {24, 20}};
    if (reverse) {
      // Exercise the ordinary backdrop's fullscreen shader as well as S2:
      // previously both required an unenabled Vulkan DrawParameters feature.
      frame.draw_image(clipped);
      frame.draw_rect({.rect = {{8, 64}, {24, 32}}, .color = {1, 0, 0, 1}});
      frame.draw_backdrop_blur({.rect = {{16, 68}, {32, 24}}, .blur_radius = 3});
    }
    frame.draw_image(tile(a, 0));
    frame.draw_image({.bounds = {{0, 48}, {8, 8}}, .asset = describe_image_asset(bitmap)});
    auto second = tile(a, 32); // Same immutable input, different scale, sampling and UI identity.
    second.asset.id = {78};
    second.bounds.size = {56, 40};
    second.sampling = ImageSamplingMode::linear;
    frame.draw_image(second);
    if (!reverse) frame.draw_image(clipped);
    frame.draw_rect({.rect = {{56, 0}, {12, 40}}, .color = {0, 1, 0, 1},
                     .clip_rect = Rect{{60, 8}, {8, 12}}});
  }));
  CHECK(compare(*renderer.last_frame_pixels(), scale));
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == 4 && stats->dropped_resources.empty());
  if (reverse) {
    CHECK(stats->backdrop_blur.blurred_backdrop_count == 1);
    const auto edge = renderer.last_frame_pixels()->pixel_rgba8(32 * scale, 80 * scale);
    CHECK(edge && (*edge)[0] > 15 && (*edge)[0] < 240 && (*edge)[1] == 0 && (*edge)[2] == 0);
    std::cout << "filter.backdrop edge_red=" << +(*edge)[0] << '\n';
  }
  return true;
}

// Capture itself disables reusable command lists. Exercise the normal path
// with a fixed layout, both unchanged inputs and same-size source changes.
bool uncaptured(Renderer& renderer, const Handle& a, const Handle& b) {
  const auto before = a->renders() + b->renders();
  for (unsigned i = 0; i < 12; ++i) {
    CHECK(submit(renderer, [&](RenderFrame& frame) {
      frame.draw_image(tile(i < 6 || i % 2 ? a : b, 0));
      frame.draw_image(tile(i < 6 || i % 2 ? b : a, 32));
    }, Capture::none));
    const auto* stats = renderer.last_frame_diagnostic_snapshot();
    CHECK(stats && stats->submitted_draws.image_count == 2 && stats->dropped_resources.empty());
  }
  CHECK(a->renders() + b->renders() == before + 24);
  std::cout << "filter.uncaptured frames=12 submissions=24\n";
  return true;
}

// Change only the first slot's immutable bytes, keeping size, kernel and
// UI identity unchanged. The adjacent slot must still sample its own image.
bool replacement(Renderer& renderer, const Handle& b) {
  const auto c = ImageFilter::create(width, height, bytes(recolored()), .25f, .125f);
  CHECK(ok(c));
  const auto before = b->renders();
  CHECK(submit(renderer, [&](RenderFrame& frame) {
    frame.draw_image(tile(*c, 0));
    frame.draw_image(tile(b, 32));
  }));
  CHECK((*c)->renders() == 1 && b->renders() == before + 1);
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == 2 && stats->dropped_resources.empty());
  CHECK(compare_replacement(*renderer.last_frame_pixels()));
  return true;
}

bool budgets(Renderer& renderer) {
  std::array<Handle, 5> inputs;
  for (auto& handle : inputs) {
    handle = ImageFilter::create(1, 1, Pixel{255,0,0,255}).value_or(nullptr);
    CHECK(handle);
  }
  const auto draw = [&](RenderFrame& frame, bool overflow) {
    for (unsigned i = 0; i < 4; ++i) frame.draw_image(tile(inputs[i], 28.f * i));
    frame.draw_image(tile(inputs[0], 112));
    auto fifth = tile(inputs[4], 140);
    if (!overflow) fifth.clip_rect = Rect{{-20, -20}, {1, 1}};
    frame.draw_image(fifth);
  };
  CHECK(submit(renderer, [&](RenderFrame& frame) { draw(frame, false); }));
  for (unsigned i = 0; i < 4; ++i) CHECK(inputs[i]->renders() == 1);
  CHECK(!inputs[4]->renders());
  const auto previous = *renderer.last_frame_pixels();
  const auto full = ImageFilter::create(2048, 2048, std::vector<std::uint8_t>(2048 * 2048 * 4));
  CHECK(ok(full));
  for (const bool pixels : {false, true}) {
    CHECK(submit(renderer, [&](RenderFrame& frame) {
      frame.invalidate_image({77}); // A rejected plan must not consume this mutation.
      if (!pixels) return draw(frame, true);
      frame.draw_image(tile(*full, 0));
      frame.draw_image(tile(inputs[4], 28)); // 4 Mi pixels plus one.
    }, Capture::reject));
    CHECK(!(*full)->renders() && !inputs[4]->renders());
    const auto& retained = *renderer.last_frame_pixels();
    CHECK(retained.width == previous.width && retained.height == previous.height &&
          retained.encoding == previous.encoding && retained.rgba8 == previous.rgba8);
  }
  return true;
}
} // namespace

bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit) {
  const auto generation = renderer.backend_info().device_generation;
  const auto a = ImageFilter::create(width, height, bytes(pattern()), .25f, .125f);
  const auto b = ImageFilter::create(width, height, bytes(alternate()), 0, .5f);
  CHECK(ok(a) && ok(b));
  CHECK(mixed(renderer, *a, *b, true, 1));
  CHECK((*a)->renders() == 1 && (*b)->renders() == 1);
  // Repeat unchanged sources, then swap their order without changing allocation sizes.
  CHECK(mixed(renderer, *a, *b, false, 1));
  CHECK(mixed(renderer, *a, *b, false, 1, true));
  constexpr auto rgba = width * height * 4;
  CHECK(audit.stable(2) && audit.staged("mixed", 2, 2 * rgba));
  CHECK((*a)->renders() == 3 && (*b)->renders() == 3);
  CHECK(uncaptured(renderer, *a, *b) && audit.stable(2));
  CHECK(audit.staged("uncaptured", 2, 2 * rgba));
  CHECK(replacement(renderer, *b) && audit.stable(2));
  CHECK(audit.staged("replacement", 3, 3 * rgba));
  CHECK(budgets(renderer) && audit.staged("budgets", 7, 3 * rgba + 16));
  CHECK(mixed(renderer, *a, *b, false, 1));
  CHECK(submit(renderer, [](cgpui::RenderFrame&) {}));
  CHECK(audit.drained("empty"));
  CHECK(ok(renderer.resize(size, {2})));
  CHECK(mixed(renderer, *a, *b, false, 2));
  CHECK(audit.staged("resized", 11, 7 * rgba + 16));
  CHECK(renderer.backend_info().device_generation == generation);
  return true;
}

} // namespace lab::filters

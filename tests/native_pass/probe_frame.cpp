#include "probe.hpp"
#include "../support/frame_pool.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <array>
#include <iostream>
#include <thread>

namespace lab::native {
namespace {
using namespace cgpui;
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel blue{0,0,255,255}, magenta{255,0,255,255}, white{255,255,255,255}, green{0,255,0,255};

bool with_native_frame(Renderer& renderer, bool capture, const auto& run) {
  return cgpui_test::with_frame_pool([&] {
    auto frame = cgpui_test::wait_for_test_frame(renderer, {std::this_thread::get_id(), true});
    if (!frame || !*frame || (capture && !(*frame)->request_pixel_capture())) return false;
    return run(**frame);
  }) != 0;
}

void direct(RenderFrame& frame, const Job& job, bool hidden) {
  frame.draw_image({.bounds = {{0,0},{32,32}}, .asset = {.id = {77}, .logical_size = {32,32},
      .pixel_width = job.pass->width, .pixel_height = job.pass->height},
      .clip_rect = hidden ? Rect{} : Rect{{0,0},{32,32}}, .native_pass = job.pass});
}

Pixel sample(const Pattern& state, unsigned x, unsigned y, Pixel background) {
  constexpr Pixel colors[]{{255,0,0,255}, green, {255,255,0,255}, {0,255,255,255}};
  constexpr unsigned left[]{2,7,12}, top[]{3,12};
  const auto dx = x - left[state.phase % 3], dy = y - top[state.phase % 2];
  return dx < 18 && dy < 15 ? colors[state.phase % 4] : background;
}

bool compare(const RendererFramePixels& pixels, std::span<const Job> jobs, unsigned scale) {
  cgpui_test::LinearPixelCheck check{pixels, "native"};
  const unsigned width = jobs.size() == 1 ? 64 : 128;
  for (unsigned v = 0; v < 64 * scale; ++v) {
    for (unsigned u = 0; u < width * scale; ++u) {
      const unsigned x = u / scale, y = v / scale;
      auto expected = blue;
      if (y < 32 && x / 32 < jobs.size())
        expected = sample(*jobs[x / 32].state, x % 32, y, blue);
      if (x < 32 && y >= 32) expected = magenta;
      if (x >= 5 && x < 24 && y >= 35 && y < 56)
        expected = sample(*jobs.front().state, x, y - 32, magenta);
      if (x >= 6 && x < 17 && y >= 14 && y < 21) expected = white;
      if (x >= 40 && x < 48 && y >= 40 && y < 48) expected = green;
      if (!check.match(u, v, expected, 1)) return false;
    }
  }
  std::cout << "native.reference scale=" << scale << " pixels=" << check.count
            << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}
} // namespace

bool compose(cgpui::RenderFrame& frame, std::span<const Job> jobs, bool upload) {
  using namespace cgpui;
  if (jobs.empty()) return false;
  const ImageAsset bitmap{.id = {77}, .logical_size = {1,1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0,255,0,255}}};
  frame.clear({0,0,1,1});
  if (upload) frame.upload_image(bitmap);
  PaintList list;
  list.fill_rect({{0,32},{32,32}}, {1,0,1,1});
  for (unsigned i = 0; i < jobs.size(); ++i)
    if (!list.draw_native({{float(i * 32),0},{32,32}}, {77}, jobs[i].pass, ImageSamplingMode::nearest))
      return false;
  list.push_clip({{5,35},{19,21}});
  if (!list.draw_native({{0,32},{32,32}}, {78}, jobs.front().pass, ImageSamplingMode::nearest)) return false;
  list.pop_clip();
  list.fill_rect({{6,14},{11,7}}, {1,1,1,1});
  list.draw_image({{40,40},{8,8}}, describe_image_asset(bitmap));
  for (const auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
  return true;
}

bool submit(cgpui::Renderer& renderer, std::span<const Job> jobs, bool capture,
            unsigned scale, bool upload, const Job* clipped) {
  std::array<unsigned, 4> calls{};
  if (jobs.size() > calls.size()) return false;
  for (unsigned i = 0; i < jobs.size(); ++i) calls[i] = jobs[i].state->calls;
  if (!with_native_frame(renderer, capture, [&](cgpui::RenderFrame& frame) {
    if (!compose(frame, jobs, upload)) return false;
    if (clipped) direct(frame, *clipped, true);
    const auto result = frame.present();
    if (!result) std::cerr << result.error().message << '\n';
    return bool(result);
  })) return false;
  for (unsigned i = 0; i < jobs.size(); ++i)
    if (!jobs[i].state->valid || jobs[i].state->calls != calls[i] + 1 || jobs[i].pass->expired()) return false;
  if (clipped && clipped->state->calls) return false;
  if (!capture) return true;
  const auto* pixels = renderer.last_frame_pixels();
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  if (clipped && renderer.backend_info().backend == cgpui::RendererBackend::metal &&
      (!stats || stats->planned_draws.image_count != jobs.size() + 3 || stats->work.pending_draw_count != 1))
    return false;
  return stats && stats->submitted_draws.image_count == jobs.size() + 2 && pixels && pixels->valid() &&
         compare(*pixels, jobs, scale);
}

bool clear_frame(cgpui::Renderer& renderer, bool capture) {
  return with_native_frame(renderer, capture, [](cgpui::RenderFrame& frame) {
    frame.clear({0,0,1,1});
    return bool(frame.present());
  });
}

bool reject(cgpui::Renderer& renderer, std::span<const Job> jobs, std::string_view reason) {
  const bool budget = reason == "targets" || reason == "pixels";
  const auto* last = renderer.last_frame_pixels();
  const auto previous = last ? last->rgba8 : std::vector<std::uint8_t>{};
  unsigned calls = 0;
  if (!with_native_frame(renderer, true, [&](cgpui::RenderFrame& frame) {
    frame.clear({1,1,1,1});
    if (budget) frame.invalidate_image({77});
    for (const auto& job : jobs) {
      calls += job.state->calls;
      direct(frame, job, false);
    }
    const auto result = frame.present();
    return !result && result.error().code == cgpui::ErrorCode::invalid_argument &&
           result.error().message.contains(budget ? "budget" : "native pass device");
  })) return false;
  for (const auto& job : jobs) calls -= job.state->calls;
  const auto* after = renderer.last_frame_pixels();
  if (calls || (previous.empty() ? after != nullptr : !after || after->rgba8 != previous)) return false;
  std::cout << "native.rejected reason=" << reason << '\n';
  return true;
}

} // namespace lab::native

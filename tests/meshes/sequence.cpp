#include "cases.hpp"
#include "../support/offscreen_submission.hpp"
#include "../support/native_probe_surface.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <algorithm>
#include <iostream>

namespace lab::meshes {
namespace {
using namespace cgpui;
using native_probe::Capture;
constexpr native_probe::Submission submit{"mesh", {1,1,1,1}};

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

void draw_tile(RenderFrame& f, const MeshPass::Handle& pass, bool hidden = false) {
  f.draw_image({.bounds = {{0,0},{32,32}}, .asset = {.id = {77}, .logical_size = {32,32},
      .pixel_width = pass->width, .pixel_height = pass->height},
      .clip_rect = hidden ? Rect{} : Rect{{0,0},{32,32}}, .mesh = pass});
}

bool draw_row(RenderFrame& frame, const Row& row, bool upload) {
  const ImageAsset bitmap{.id = {77}, .logical_size = {1,1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0,255,0,255}}};
  if (upload) frame.upload_image(bitmap);
  PaintList list;
  // Overlap a UI bitmap and all four producer identities intentionally.
  for (unsigned i = 0; i < row.size(); ++i) {
    if (i == 3) list.push_clip({{108,0},{28,32}});
    CHECK(list.draw_mesh({{float(i * 36),0},{32,32}}, {77}, row[i].pass, ImageSamplingMode::nearest));
    if (i == 3) list.pop_clip();
  }
  CHECK(list.draw_mesh({{0,36},{32,32}}, {78}, row[0].pass, ImageSamplingMode::nearest));
  list.draw_image({{44,44},{8,8}}, describe_image_asset(bitmap));
  list.push_clip({{14,48},{4,8}});
  list.fill_rect({{10,44},{14,16}}, {0,1,0,1});
  list.pop_clip();
  for (auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
  return true;
}

bool verify(Renderer& renderer, const Row& row, unsigned scale = 1, bool upload = false) {
  CHECK(submit(renderer, Capture::reference, [&](auto& f) { return draw_row(f, row, upload); }));
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == 6 && stats->dropped_resources.empty());
  return compare(*renderer.last_frame_pixels(), row, scale);
}

bool budgets(Renderer& renderer, const Row& row) {
  const auto extra = create_case(row[0].pass->program, Mode::normal, 1);
  const auto full = create_case(row[0].pass->program, Mode::normal, 2048);
  CHECK(extra && full);
  CHECK(submit(renderer, Capture::reference, [&](auto& f) {
    draw_tile(f, extra, true); // A fully clipped fifth pass consumes no target.
    return draw_row(f, row, false);
  }));
  CHECK(compare(*renderer.last_frame_pixels(), row, 1));
  const auto previous = renderer.last_frame_pixels()->rgba8;
  for (bool pixels : {false, true}) {
    CHECK(submit(renderer, Capture::reject_budget, [&](auto& f) {
      f.invalidate_image({77});
      if (pixels) draw_tile(f, full);
      else for (auto& item : row) draw_tile(f, item.pass);
      draw_tile(f, extra);
      return true;
    }));
    CHECK(renderer.last_frame_pixels()->rgba8 == previous);
    CHECK(!extra->renders() && !extra->reuses() && !full->renders());
  }
  return verify(renderer, row); // The retained bitmap must still be green.
}

bool wrong_target(Renderer& renderer, Row& row, const MeshProgram::Handle& wrong) {
  const auto unsupported = create_case(wrong, Mode::normal);
  CHECK(unsupported);
  const auto before = renderer.backend_info();
  const auto previous = *renderer.last_frame_pixels();
  const auto submitted = renderer.last_frame_diagnostic_snapshot()->work.submitted_work;
  CHECK(submit(renderer, Capture::reject_target, [&](auto& f) {
    f.invalidate_image({77});
    draw_tile(f, row.front().pass); // A valid prefix must not publish a reuse.
    draw_tile(f, unsupported);
    return true;
  }));
  const auto after = renderer.backend_info();
  CHECK(native_probe::same_device(before, after) && before.device_generation == after.device_generation);
  const auto* retained = renderer.last_frame_pixels();
  CHECK(retained->width == previous.width && retained->height == previous.height &&
        retained->encoding == previous.encoding && retained->rgba8 == previous.rgba8);
  const auto* history = renderer.last_frame_diagnostic_snapshot();
  CHECK(history && history->work.submitted_work == submitted);
  for (const auto& item : row) CHECK(item.pass->renders() == 1 && item.pass->reuses() == 15);
  // Rotate to distinguish the recovery from stale readback. A fully clipped
  // nonmatching pass needs no target; the invalidated bitmap must still draw.
  std::ranges::rotate(row, row.begin() + 1);
  CHECK(submit(renderer, Capture::reference, [&](auto& f) {
    draw_tile(f, unsupported, true);
    return draw_row(f, row, false);
  }));
  CHECK(compare(*renderer.last_frame_pixels(), row, 1));
  CHECK(!unsupported->renders() && !unsupported->reuses());
  for (const auto& item : row) CHECK(item.pass->renders() == 1 && item.pass->reuses() == 16);
  std::cout << "mesh.target recovered=1 renders=4 reuses=64\n";
  return true;
}
} // namespace

bool sequence(Renderer& renderer, Size size, Retirement& audit,
              const MeshProgram::Handle& tint, const MeshProgram::Handle& swap,
              const MeshProgram::Handle& wrong) {
  using enum Mode;
  const auto generation = renderer.backend_info().device_generation;
  Row row{};
  for (auto modes : {std::array{normal,reverse,no_write,blend}, std::array{mirror,equal_less,equal_pass,always},
                     std::array{padded,shifted,reverse_blend,mirror_shifted}}) {
    for (unsigned i = 0; i < row.size(); ++i) {
      const auto mode = modes[i];
      row[i] = {mode, create_case(mode == mirror || mode == mirror_shifted ? swap : tint, mode)};
      CHECK(row[i].pass);
    }
    CHECK(verify(renderer, row, 1, modes.front() == normal));
    std::ranges::reverse(row);
    CHECK(verify(renderer, row));
    CHECK(audit.stable(4));
    for (auto& item : row) CHECK(item.pass->renders() == 1 && item.pass->reuses() == 1);
  }
  for (unsigned i = 0; i < 12; ++i) {
    std::ranges::rotate(row, row.begin() + 1);
    CHECK(submit(renderer, Capture::none, [&](auto& f) { return draw_row(f, row, false); }));
  }
  for (auto& item : row) CHECK(item.pass->renders() == 1 && item.pass->reuses() == 13);
  std::cout << "mesh.uncaptured frames=12 reuses=48\n";
  CHECK(audit.stable(4) && budgets(renderer, row));
  if (wrong) CHECK(wrong_target(renderer, row, wrong) && audit.stable(4));
  CHECK(submit(renderer, Capture::reference, [](auto&) { return true; }));
  CHECK(audit.drained("empty"));
  if (auto resized = renderer.resize(size, {2}); !resized) {
    std::cerr << resized.error().message << '\n';
    return false;
  }
  CHECK(verify(renderer, row, 2));
  return renderer.backend_info().device_generation == generation;
}

} // namespace lab::meshes

#include "cases.hpp"
#include "../support/offscreen_submission.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <algorithm>
#include <iostream>

namespace lab::graph {
namespace {
using namespace cgpui;
using native_probe::Capture;
constexpr native_probe::Submission submit{"graph", {0,0,1,1}};

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool draw_row(RenderFrame& frame, const Row& row, bool upload = false) {
  const ImageAsset bitmap{.id = {77}, .logical_size = {1,1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0,255,0,255}}};
  if (upload) frame.upload_image(bitmap);
  PaintList list;
  // No explicit source draws: the frame must discover the hidden S2/S4
  // producers, despite duplicate image IDs and reversed UI order.
  for (unsigned i = 0; i < row.size(); ++i)
    CHECK(list.draw_mesh({{float(i * 36),0},{32,32}}, {77}, row[i].pass, ImageSamplingMode::nearest));
  list.push_clip({{2,36},{28,32}});
  CHECK(list.draw_mesh({{0,36},{32,32}}, {78}, row[0].pass, ImageSamplingMode::nearest));
  list.pop_clip();
  list.draw_image({{44,44},{8,8}}, describe_image_asset(bitmap));
  for (const auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
  return true;
}

bool counts(const Row& row, unsigned n) {
  for (const auto& [tile, pass] : row) {
    CHECK(pass);
    const unsigned reused = tile == Tile::plain && n ? n - 1 : 0;
    CHECK(pass->renders() == n - reused && pass->reuses() == reused);
    if (tile == Tile::first) CHECK(pass->compute_input && pass->compute_input->dispatches() == n);
    if (tile == Tile::filtered) CHECK(pass->filter_input && pass->filter_input->renders() == n);
  }
  return true;
}

bool verify(Renderer& renderer, const Row& row, unsigned n, unsigned scale = 1) {
  CHECK(submit(renderer, Capture::reference, [&](auto& f) { return draw_row(f, row); }));
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == 6 && stats->dropped_resources.empty());
  CHECK(counts(row, n));
  return compare(*renderer.last_frame_pixels(), row, scale);
}

bool budgets(Renderer& renderer, const Row& row, const Row& mixed, const Programs& programs) {
  const auto extra = mixed.front().pass;
  const std::vector<std::uint32_t> input(ComputePass::max_inputs);
  const auto full = ComputePass::create({32,32,programs.bars,input,4,{32}});
  CHECK(full);
  auto additional = [&](RenderFrame& f, bool hidden, bool mesh) {
    ImageDraw draw{.bounds = {{0,0},{32,32}}, .asset = {.id = {77}, .logical_size = {32,32},
        .pixel_width = 32, .pixel_height = 32}, .clip_rect = hidden ? Rect{} : Rect{{0,0},{32,32}}};
    if (mesh) draw.mesh = extra;
    else draw.compute = *full;
    f.draw_image(draw);
  };
  CHECK(submit(renderer, Capture::reference, [&](auto& f) {
    for (bool mesh : {true, false}) additional(f, true, mesh);
    return draw_row(f, row, true);
  }));
  if (renderer.backend_info().backend == RendererBackend::metal) {
    // Two clipped images share one batch. The three visible batches are
    // the row, the clipped duplicate that still draws, and the bitmap.
    const auto* stats = renderer.last_frame_diagnostic_snapshot();
    CHECK(stats && stats->planned_draws.image_count == 8 && stats->submitted_draws.image_count == 6);
    CHECK(stats->planned_draws.total_count == 8 && stats->submitted_draws.total_count == 6);
    const auto& work = stats->work;
    CHECK(work.planned_work.batch_count == 4 && work.submitted_work.batch_count == 3);
    CHECK(work.planned_work.command_count == 8 && work.submitted_work.command_count == 6);
    CHECK(work.planned_work.draw_count == 8 && work.submitted_work.draw_count == 6);
    CHECK(work.pending_batch_count == 1 && work.pending_draw_count == 2 && stats->dropped_resources.empty());
  }
  CHECK(compare(*renderer.last_frame_pixels(), row, 1));
  const auto previous = renderer.last_frame_pixels()->rgba8;
  for (bool mesh : {true, false}) {
    // Either graph in isolation fits. The extra dispatch by itself also
    // fits. Only the combined visible frame exceeds each respective cap.
    const native_probe::Submission reject{"graph", {0,0,1,1}, mesh ? "mesh target" : "compute target"};
    CHECK(reject(renderer, Capture::reject_budget, [&](auto& f) {
      f.invalidate_image({77});
      CHECK(draw_row(f, row));
      additional(f, false, mesh);
      return true;
    }));
    CHECK(renderer.last_frame_pixels()->rgba8 == previous);
    CHECK(counts(row, 1) && counts(mixed, 0) && !(*full)->dispatches());
  }
  return true;
}
} // namespace

bool sequence(Renderer& renderer, Size size, Retirement& audit, const Programs& programs) {
  const auto generation = renderer.backend_info().device_generation;
  auto shared = record(programs, false), mixed = record(programs, true);
  CHECK(counts(shared, 0) && counts(mixed, 0));
  CHECK(budgets(renderer, shared, mixed, programs));
  std::ranges::reverse(shared);
  CHECK(verify(renderer, shared, 2)); // retained bitmap survived both rejected invalidations
  CHECK(verify(renderer, mixed, 1));
  std::ranges::reverse(mixed);
  CHECK(verify(renderer, mixed, 2));
  CHECK(audit.compute.uploads == 2 && audit.meshes.stable(4));
  for (unsigned i = 0; i < 12; ++i) {
    std::ranges::rotate(mixed, mixed.begin() + 1);
    CHECK(submit(renderer, Capture::none, [&](auto& f) { return draw_row(f, mixed); }));
  }
  CHECK(counts(mixed, 14) && audit.compute.uploads == 2);
  std::cout << "graph.uncaptured frames=12 dispatches=12 sampled=36 plain_reuses=12\n";
  CHECK(verify(renderer, mixed, 15));
  CHECK(verify(renderer, shared, 3));
  std::ranges::reverse(shared);
  CHECK(verify(renderer, shared, 4));
  CHECK(audit.meshes.stable(4) && audit.filters.stable(2) && audit.compute.stable(1));
  CHECK(audit.compute.uploads == 3);
  CHECK(submit(renderer, Capture::reference, [](auto&) { return true; }));
  CHECK(audit.drained("empty"));
  CHECK(renderer.resize(size, {2}));
  CHECK(verify(renderer, shared, 5, 2));
  CHECK(audit.meshes.stable(8) && audit.filters.stable(3) && audit.compute.stable(2));
  CHECK(audit.compute.uploads == 4 && audit.compute.bytes == 4 * 129 * sizeof(std::uint32_t));
  std::cout << "graph.input uploads=" << audit.compute.uploads << " bytes=" << audit.compute.bytes << '\n';
  return renderer.backend_info().device_generation == generation;
}
} // namespace lab::graph

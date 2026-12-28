#include "cases.hpp"
#include "probe_options.hpp"
#include "../support/frame_pool.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../support/native_probe_surface.hpp"
#include "../support/offscreen_submission.hpp"

#include <iostream>
#include <thread>

namespace lab::graph {
namespace {
using namespace cgpui;

bool marker(Renderer& owner, bool upload, const MeshPass::Handle& hidden = {}) {
  constexpr native_probe::Submission submit{"graph", {0,0,1,1}};
  const ImageAsset bitmap{.id = {77}, .logical_size = {1,1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0,255,0,255}}};
  if (!submit(owner, native_probe::Capture::reference, [&](RenderFrame& frame) {
    if (upload) frame.upload_image(bitmap);
    if (hidden) frame.draw_image({.bounds = {{0,0},{32,32}},
        .asset = {.id = {77}, .logical_size = {32,32}, .pixel_width = 32, .pixel_height = 32},
        .clip_rect = Rect{}, .mesh = hidden});
    // Move the retained bitmap to distinguish a recovery from stale readback.
    frame.draw_image({.bounds = {{upload ? 0.F : 8.F,0},{8,8}}, .asset = describe_image_asset(bitmap)});
    return true;
  })) return false;
  cgpui_test::LinearPixelCheck check{*owner.last_frame_pixels(), "graph.target"};
  return check.match(upload ? 3 : 11, 3, {0,255,0,255}, 0) &&
         check.match(upload ? 11 : 3, 3, {0,0,255,255}, 0) && check.match(10, 10, {0,0,255,255}, 0);
}

bool visible(Renderer& owner, const MeshPass::Handle& root, bool bars) {
  auto frame = cgpui_test::wait_for_test_frame(owner, {std::this_thread::get_id(), true});
  if (!frame || !*frame || !(*frame)->request_pixel_capture()) return false;
  (*frame)->invalidate_image({77});
  (*frame)->draw_image({.bounds = {{0,0},{32,32}},
      .asset = {.id = {77}, .logical_size = {32,32}, .pixel_width = 32, .pixel_height = 32}, .mesh = root});
  const auto result = (*frame)->present();
  if (result || result.error().code != ErrorCode::unsupported_platform ||
      !result.error().message.contains(bars ? "compute target" : "mesh target")) {
    std::cerr << "graph.target: " << (result ? "unexpected acceptance" : result.error().message) << '\n';
    return false;
  }
  std::cout << "graph.rejected " << result.error().message << '\n';
  return true;
}
} // namespace

bool reject_target(cgpui::Renderer& owner, const Programs& programs) {
  const auto device = owner.backend_info();
  const auto missing = classify(programs, device.backend);
  if (missing == ProgramSet::invalid || missing == ProgramSet::complete) return false;
  const bool bars = missing == ProgramSet::missing_bars, tint = missing == ProgramSet::missing_tint;
  const auto mixed = record(programs, true);
  // Only the valid consumer is requested. Its hidden S3, S4 or S5 prerequisite
  // must fail before applying the pending invalidation to the bitmap.
  const auto& root = mixed[tint ? 0 : 1].pass;
  if (!root || !root->mesh_input || !marker(owner, true, root) || !owner.last_frame_diagnostic_snapshot()) return false;
  const auto before = *owner.last_frame_pixels();
  const auto history = *owner.last_frame_diagnostic_snapshot();
  if (device.backend == RendererBackend::metal &&
      (history.planned_draws.image_count != 2 || history.submitted_draws.image_count != 1 ||
       history.work.planned_work.batch_count != 2 || history.work.submitted_work.batch_count != 1 ||
       history.work.pending_draw_count != 1 || !history.dropped_resources.empty())) return false;
  if (!cgpui_test::with_frame_pool([&] { return visible(owner, root, bars); })) return false;
  const auto* retained = owner.last_frame_pixels();
  const auto* stats = owner.last_frame_diagnostic_snapshot();
  if (!retained || retained->width != before.width || retained->height != before.height ||
      retained->encoding != before.encoding || retained->rgba8 != before.rgba8 ||
      !stats || stats->work.planned_work != history.work.planned_work ||
      stats->work.submitted_work != history.work.submitted_work ||
      stats->submitted_draws.image_count != history.submitted_draws.image_count ||
      stats->timings.total_nanoseconds != history.timings.total_nanoseconds) return false;
  if (!marker(owner, false) || !native_probe::same_device(device, owner.backend_info()) ||
      device.device_generation != owner.backend_info().device_generation) return false;
  for (const auto& item : mixed)
    if (item.pass->renders() || item.pass->reuses() ||
        (item.pass->compute_input && item.pass->compute_input->dispatches())) return false;
  std::cout << "graph.target rejected=" << (bars ? "S4" : tint ? "S3" : "S5")
            << " submitted=0 bitmap=retained\n";
  return true;
}
} // namespace lab::graph

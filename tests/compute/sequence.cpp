#include "cases.hpp"
#include "../support/offscreen_submission.hpp"
#include "../support/native_probe_surface.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <algorithm>
#include <iostream>

namespace lab::compute {
namespace {
using namespace cgpui;
using native_probe::Capture;
constexpr native_probe::Submission submit{"compute", {0,0,1,1}};
constexpr unsigned lengths[]{65,1003,129,1};
constexpr auto batch_bytes = (65 + 1003 + 129 + 1) * sizeof(std::uint32_t);

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool draw_row(RenderFrame& frame, std::span<const Case> row, bool upload) {
  const ImageAsset bitmap{.id = {77}, .logical_size = {1,1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0,255,0,255}}};
  if (upload) frame.upload_image(bitmap);
  PaintList list;
  for (unsigned i = 0; i < row.size(); ++i)
    CHECK(list.draw_compute({{float(i * 36),0},{33,32}}, {77}, row[i].pass, ImageSamplingMode::nearest));
  list.push_clip({{2,36},{28,32}});
  CHECK(list.draw_compute({{0,36},{33,32}}, {78}, row[0].pass, ImageSamplingMode::nearest));
  list.pop_clip();
  list.draw_image({{44,44},{8,8}}, describe_image_asset(bitmap));
  for (auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
  return true;
}

bool verify(Renderer& renderer, std::span<const Case> row, unsigned scale = 1, bool upload = false) {
  CHECK(submit(renderer, Capture::reference, [&](auto& f) { return draw_row(f, row, upload); }));
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->submitted_draws.image_count == row.size() + 2 && stats->dropped_resources.empty());
  return compare(*renderer.last_frame_pixels(), row, scale);
}

void draw(RenderFrame& frame, const ComputePass::Handle& pass, bool hidden = false) {
  frame.draw_image({.bounds = {{0,0},{33,32}}, .asset = {.id = {77}, .logical_size = {33,32},
      .pixel_width = pass->width, .pixel_height = pass->height},
      .clip_rect = hidden ? Rect{} : Rect{{0,0},{33,32}}, .compute = pass});
}

bool wrong_target(Renderer& renderer, Row& row, const ComputeProgram::Handle& wrong, Retirement& audit) {
  constexpr std::uint32_t data[]{7};
  const auto unsupported = ComputePass::create({33,32,wrong,data,17}).value_or(nullptr);
  CHECK(unsupported);
  const auto before = renderer.backend_info();
  const auto previous = *renderer.last_frame_pixels();
  const auto history = *renderer.last_frame_diagnostic_snapshot();
  CHECK(submit(renderer, Capture::reject_target, [&](auto& f) {
    f.invalidate_image({77});
    draw(f, row.front().pass); // No dispatch for an otherwise valid prefix.
    draw(f, unsupported);
    return true;
  }));
  const auto after = renderer.backend_info();
  CHECK(native_probe::same_device(before, after) && before.device_generation == after.device_generation);
  const auto* retained = renderer.last_frame_pixels();
  CHECK(retained->width == previous.width && retained->height == previous.height &&
        retained->encoding == previous.encoding && retained->rgba8 == previous.rgba8);
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  CHECK(stats && stats->work.submitted_work == history.work.submitted_work &&
        stats->work.planned_work == history.work.planned_work && stats->dropped_resources.empty() &&
        stats->submitted_draws.image_count == history.submitted_draws.image_count &&
        stats->timings.total_nanoseconds == history.timings.total_nanoseconds);
  CHECK(!unsupported->dispatches() && audit.uploads == 12 && audit.bytes == 3 * batch_bytes);
  for (const auto& item : row) CHECK(item.pass->dispatches() == 16);
  // Rotate so stale capture fails. Redispatch all four, but upload nothing;
  // the fully clipped invalid target needs neither a pipeline nor a slot.
  std::ranges::rotate(row, row.begin() + 1);
  CHECK(submit(renderer, Capture::reference, [&](auto& f) {
    draw(f, unsupported, true);
    return draw_row(f, row, false);
  }));
  CHECK(compare(*renderer.last_frame_pixels(), row, 1));
  CHECK(!unsupported->dispatches() && audit.uploads == 12 && audit.bytes == 3 * batch_bytes);
  for (const auto& item : row) CHECK(item.pass->dispatches() == 17);
  std::cout << "compute.target recovered=1 dispatches=68 input_bytes=0\n";
  return audit.stable(4);
}

bool budgets(Renderer& renderer, Row& row, const Programs& programs, Retirement& audit,
             const ComputeProgram::Handle& wrong) {
  constexpr std::uint32_t input[]{1};
  const auto extra = ComputePass::create({1,1,programs[0],input,1}).value();
  const auto full = ComputePass::create({2048,2048,programs[0],input,1}).value();
  const auto large = histogram(programs, Mode::count, ComputePass::max_inputs, 3);
  CHECK(large.pass && large.pass->groups == ComputePass::max_groups);
  CHECK(submit(renderer, Capture::reference, [&](auto& f) {
    draw(f, extra, true); // Fully clipped: not a fifth dispatch.
    return draw_row(f, row, false);
  }));
  CHECK(compare(*renderer.last_frame_pixels(), row, 1));
  const auto previous = renderer.last_frame_pixels()->rgba8;
  for (auto excess : {ComputePass::Handle{}, full, large.pass}) {
    CHECK(submit(renderer, Capture::reject_budget, [&](auto& f) {
      f.invalidate_image({77});
      if (excess) draw(f, excess);
      else for (auto& item : row) draw(f, item.pass);
      draw(f, extra);
      return true;
    }));
    CHECK(renderer.last_frame_pixels()->rgba8 == previous);
    CHECK(!extra->dispatches() && !full->dispatches() && !large.pass->dispatches());
  }
  CHECK(verify(renderer, row) && audit.stable(4));
  CHECK(audit.uploads == 12 && audit.bytes == 3 * batch_bytes);
  for (auto& item : row) CHECK(item.pass->dispatches() == 16);
  if (wrong) CHECK(wrong_target(renderer, row, wrong, audit));
  CHECK(verify(renderer, std::span{&large,1}) && large.pass->dispatches() == 1);
  std::cout << "compute.boundary inputs=" << large.pass->input.size() << " groups=" << large.pass->groups << '\n';
  return audit.stable(5);
}
} // namespace

bool sequence(Renderer& renderer, Size size, Retirement& audit, const Programs& programs,
              const ComputeProgram::Handle& wrong) {
  using enum Mode;
  const auto generation = renderer.backend_info().device_generation;
  Row row{};
  unsigned seed = 0;
  for (auto modes : {std::array{count,weighted,bars,count}, std::array{weighted,count,count,weighted},
                     std::array{bars,weighted,count,bars}}) {
    for (unsigned i = 0; i < row.size(); ++i) {
      row[i] = histogram(programs, modes[i], lengths[i], ++seed);
      CHECK(row[i].pass);
    }
    CHECK(verify(renderer, row, 1, seed == 4));
    std::ranges::reverse(row);
    CHECK(verify(renderer, row) && audit.stable(4));
    CHECK(audit.uploads == seed && audit.bytes == (seed / 4) * batch_bytes);
    for (auto& item : row) CHECK(item.pass->dispatches() == 2);
  }
  for (unsigned i = 0; i < 12; ++i) {
    std::ranges::rotate(row, row.begin() + 1);
    CHECK(submit(renderer, Capture::none, [&](auto& f) { return draw_row(f, row, false); }));
  }
  for (auto& item : row) CHECK(item.pass->dispatches() == 14);
  CHECK(audit.uploads == 12 && audit.bytes == 3 * batch_bytes);
  std::cout << "compute.uncaptured frames=12 dispatches=48 input_bytes=0\n";
  CHECK(audit.stable(4) && budgets(renderer, row, programs, audit, wrong));
  CHECK(submit(renderer, Capture::reference, [](auto&) { return true; }));
  CHECK(audit.drained("empty"));
  CHECK(renderer.resize(size, {2}));
  CHECK(verify(renderer, row, 2) && audit.stable(9));
  CHECK(audit.uploads == 17 && audit.bytes == 4 * batch_bytes + ComputePass::max_inputs * sizeof(std::uint32_t));
  std::cout << "compute.input uploads=" << audit.uploads << " bytes=" << audit.bytes << '\n';
  for (auto& item : row) CHECK(item.pass->dispatches() == (wrong ? 18 : 17));
  return renderer.backend_info().device_generation == generation;
}

} // namespace lab::compute

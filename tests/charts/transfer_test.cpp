#include "transfer_checks.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace charts_transfer;
  FrameStatistics frame;
  frame.image_command_count = frame.present_count = 1;
  CHECK(!submitted(frame, 0));
  auto& r = frame.renderer_frame.emplace();
  r.planned_draws.image_count = r.submitted_draws.image_count = 1;
  auto traffic = [&](std::size_t pixels, std::size_t glyphs) {
    r.upload_bytes = {glyphs, pixels, glyphs + pixels};
    RendererFrameWork work{1, 1, pixels + glyphs, 1};
    r.work = compare_renderer_frame_work(work, work);
  };
  traffic(0, 50);
  CHECK(submitted(frame, 0) && !submitted(frame, 50));
  traffic(128, 20);
  CHECK(submitted(frame, 128) && !submitted(frame, 0) && !submitted(frame, 148));
  const auto bad = [&](auto change) {
    auto copy = frame;
    change(*copy.renderer_frame);
    return !submitted(copy, 128);
  };
  CHECK(bad([](auto& d) { d.work.pending_upload_byte_count = 1; }));
  CHECK(bad([](auto& d) { --d.work.submitted_work.upload_byte_count; }));
  CHECK(bad([](auto& d) { d.upload_bytes.saturated = true; }));
  CHECK(bad([](auto& d) { d.upload_bytes.glyph_atlas_byte_count = 0; }));
  CHECK(bad([](auto& d) { d.dropped_resource_count = 1; }));
  CHECK(bad([](auto& d) { d.submitted_draws.image_count = 0; }));
  CHECK(bad([](auto& d) { d.timings.saturated = true; }));
  frame.image_command_count = 12;
  CHECK(!submitted(frame, 128, 12));
  r.planned_draws.image_count = r.submitted_draws.image_count = 12;
  CHECK(submitted(frame, 128, 12) && !submitted(frame, 128));
  frame.image_command_count = r.planned_draws.image_count = r.submitted_draws.image_count = 1;
  frame.present_count = 0;
  CHECK(!submitted(frame, 128));

  for (const auto& load : workloads) {
    const auto count = initial + (load.append ? batch : 0);
    const charts::Metrics before{load.frozen ? 250'000 : initial, 100, 10, 1, 1, 1, 2048, 32, 16};
    auto m = before;
    if (load.rebuild) {
      m.visible = count;
      ++m.queries;
      ++m.builds;
    }
    if (load.rebuild || load.replay) {
      ++m.uploads;
      m.bytes += load.compact ? 1024 : 2048;
    }
    CHECK(requested(load, before, m, count));
    auto stale = m;
    stale.bytes ^= 128;
    CHECK(!requested(load, before, stale, count));
    if (load.compact) {
      stale.bytes = before.bytes;
      CHECK(!requested(load, before, stale, count));
      stale.bytes += 2048;
      CHECK(!requested(load, before, stale, count));
    }
    ++m.builds;
    CHECK(!requested(load, before, m, count));
  }
}

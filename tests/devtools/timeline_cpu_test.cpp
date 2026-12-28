#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/timeline.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <limits>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
using Times = RendererFrameTimings;
constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
static_assert(std::is_trivially_copyable_v<Presented>);
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool equal(const Times& a, const Times& b) {
  return a.total_nanoseconds == b.total_nanoseconds && a.saturated == b.saturated &&
         a.pacing_wait_nanoseconds == b.pacing_wait_nanoseconds &&
         a.resource_preparation_nanoseconds == b.resource_preparation_nanoseconds &&
         a.image_acquisition_nanoseconds == b.image_acquisition_nanoseconds &&
         a.command_recording_nanoseconds == b.command_recording_nanoseconds &&
         a.queue_submission_nanoseconds == b.queue_submission_nanoseconds &&
         a.presentation_nanoseconds == b.presentation_nanoseconds;
}

bool windows() {
  TestApp app;
  auto first = app.open_window({}, std::make_unique<lab::Progress>());
  auto second = app.open_window({}, std::make_unique<lab::Progress>());
  FrameObserver observer(app);
  observer.set_resource_revision(7);
  first.draw_frame();
  observer.set_resource_revision(8);
  second.draw_frame();
  CHECK(observer.latest(first) && observer.latest(second));

  // Synthesize timings on copies only. The TestApp renderer is not a timing source.
  auto a = *observer.latest(first), b = *observer.latest(second);
  const Times full{11, 12, 13, 14, 15, 16, 81};
  const Times sparse{.queue_submission_nanoseconds = 4, .total_nanoseconds = 4};
  a.statistics.renderer_frame.emplace().timings = full;
  b.statistics.renderer_frame.emplace().timings = sparse;
  Timeline log;
  const auto& rows = log.entries();
  CHECK(!log.record(a));
  log.open(first.runtime_id(), second.runtime_id());
  CHECK(log.record(a));
  a.statistics.renderer_frame.reset();
  log.pause();
  CHECK(!log.record(b) && rows.size() == 1 && equal(std::get<Presented>(rows[0].detail).stages, full));
  log.pause();
  CHECK(log.record(b));
  b.statistics.renderer_frame->timings = {};
  CHECK(rows.size() == 2 && rows[0].window == second.runtime_id() && rows[1].window == first.runtime_id());
  const auto& latest = std::get<Presented>(rows[0].detail);
  const auto& prior = std::get<Presented>(rows[1].detail);
  CHECK(latest.revision == 8 && latest.frame == b.key.present_sequence && equal(latest.stages, sparse));
  CHECK(prior.revision == 7 && prior.frame == a.key.present_sequence && equal(prior.stages, full));
  log.open(second.runtime_id(), WindowRuntimeId{999});
  CHECK(rows.empty() && !log.record(a) && log.record(b));
  CHECK(equal(std::get<Presented>(rows.front().detail).stages, {}));
  return true;
}

bool unavailable() {
  Timeline log;
  log.open({5}, {6});
  FrameSample frame{.key = {.window = {5}, .present_sequence = 1}};
  frame.statistics.frame_time_ms = 1.75;
  CHECK(log.record(frame));
  CHECK(equal(std::get<Presented>(log.entries().front().detail).stages, {}));
  auto& renderer = frame.statistics.renderer_frame.emplace();
  renderer.submitted_draws.total_count = 17;
  for (const Times invalid : {Times{}, Times{.total_nanoseconds = 1}, Times{1, 0, 0, 0, 0, 0, 0},
                              Times{1, 2, 3, 4, 5, 6, 21, true}, Times{1, 2, 3, 4, 5, 6, 20},
                              Times{1, 2, 3, 4, 5, 6, 22}, Times{maximum, 2, 0, 0, 0, 0, 1},
                              Times{0, 0, 0, 0, maximum, 2, 1}}) {
    renderer.timings = invalid;
    ++frame.key.present_sequence;
    CHECK(log.record(frame));
    const auto& row = std::get<Presented>(log.entries().front().detail);
    CHECK(equal(row.stages, {}) && row.submitted == 17 && row.frame == frame.key.present_sequence);
    CHECK(row.cpu_ms == (invalid.saturated ? std::nullopt : std::optional<double>{1.75}));
  }
  renderer.timings = Times{maximum - 5, 1, 1, 1, 1, 1, maximum};
  ++frame.key.present_sequence;
  CHECK(log.record(frame));
  CHECK(equal(std::get<Presented>(log.entries().front().detail).stages, renderer.timings));
  return true;
}
} // namespace

int main() {
  if (!windows()) return 1;
  return unavailable() ? 0 : 2;
}

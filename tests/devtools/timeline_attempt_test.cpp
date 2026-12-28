#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/panel_attempt.hpp"
#include "../../examples/inspector/session.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
constexpr WindowRuntimeId a{7}, b{9};
static_assert(std::is_trivially_copyable_v<Entry>);
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool labels() {
  MissedAttempt attempt{a, 23, 11, 17, AttemptStop::before_stage, 0};
  const auto [id, detail] = attempt_lines(attempt);
  CHECK(id == "Attempt 11    Generation 23    r17" && detail == "Last checkpoint: before staging");
  attempt.stop = AttemptStop::render;
  CHECK(attempt_lines(attempt).second == "Last checkpoint: render");
  attempt.stop = AttemptStop::not_ready;
  CHECK(attempt_lines(attempt).second == "Deferred: frame not ready");
  attempt.stop = AttemptStop::present;
  CHECK(attempt_lines(attempt).second == "Last checkpoint: before present");
  attempt.stop = AttemptStop::after_present;
  CHECK(attempt_lines(attempt).second == "Last checkpoint: after present");
  attempt.stop = AttemptStop::sample_limit;
  CHECK(attempt_lines(attempt).second == "Presented: observation limit reached");
  attempt.dropped = 31;
  CHECK(attempt_lines(attempt).second.ends_with("Earlier attempts lost: 31"));
  return true;
}

bool history() {
  Timeline log;
  const auto& rows = log.entries();
  MissedAttempt attempt{a, 2, 6, 3, AttemptStop::present, 0};
  CHECK(!log.record(attempt));
  log.open(a, b);
  CHECK(!log.record(MissedAttempt{{77}, 2, 6, 3, AttemptStop::present, 0}));
  CHECK(!log.record(MissedAttempt{a, 0, 6, 3, AttemptStop::present, 0}));
  CHECK(!log.record(MissedAttempt{a, 2, 0, 3, AttemptStop::present, 0}));
  CHECK(log.record(attempt));
  attempt.window = b;
  attempt.stop = AttemptStop::not_ready;
  CHECK(log.record(attempt));
  CHECK(log.record(FrameSample{.key = {.window = a, .generation = 2, .present_sequence = 4}}));
  CHECK(rows.size() == 3 && rows.front().sequence == 3 && std::get<Presented>(rows[0].detail).frame == 4);
  CHECK(rows[1].window == b && std::get<AttemptRun>(rows[1].detail).first.stop == AttemptStop::not_ready);
  CHECK(rows[2].window == a && std::get<AttemptRun>(rows[2].detail).first.stop == AttemptStop::present);
  log.scroll(1);
  CHECK(!log.record(attempt) && rows.size() == 3);
  return true;
}

bool admission_storm() {
  Timeline log;
  log.open(a, b);
  CHECK(log.record(Reload{Commit::applied, 2, 2}));
  for (std::uint64_t n = 1; n <= 256; ++n)
    CHECK(log.record(MissedAttempt{a, 1, n, 2, AttemptStop::not_ready, 0}));
  const auto& rows = log.entries();
  CHECK(rows.size() == 2 && std::holds_alternative<Reload>(rows.back().detail));
  const auto& run = std::get<AttemptRun>(rows.front().detail);
  CHECK(run.first.attempt == 1 && run.last == 256 && rows.front().sequence == 2);
  CHECK(attempt_lines(run.first, run.last).first.starts_with("Attempt 1 - 256 "));
  for (auto row : {MissedAttempt{a, 1, 257, 2, AttemptStop::not_ready, 7},
                   MissedAttempt{a, 1, 259, 2, AttemptStop::not_ready, 0},
                   MissedAttempt{a, 1, 260, 3, AttemptStop::not_ready, 0},
                   MissedAttempt{b, 1, 261, 3, AttemptStop::not_ready, 0},
                   MissedAttempt{b, 2, 262, 3, AttemptStop::not_ready, 0},
                   MissedAttempt{b, 2, 263, 3, AttemptStop::render, 0},
                   MissedAttempt{b, 2, 264, 3, AttemptStop::render, 0}})
    CHECK(log.record(row));
  CHECK(rows.size() == 9 && rows.front().sequence == 9);
  return true;
}

bool controls() {
  TestApp app;
  auto first = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto second = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  Session session;
  session.root = first.runtime_id();
  session.other = second.runtime_id();
  session.observer = std::make_unique<FrameObserver>(app, ObservationLimits{.max_nodes = 1});
  auto& observer = *session.observer;
  const auto& rows = session.timeline.entries();
  first.draw_frame();
  CHECK(observer.status(session.root) == ObservationStatus::limit_exceeded && !observer.take_missed_attempt());
  session.trace_control(TraceControl::open);
  observer.set_resource_revision(8);
  first.draw_frame();
  observer.set_resource_revision(9);
  second.draw_frame();
  session.trace_control(TraceControl::pause);
  CHECK(rows.size() == 2 && rows[0].window == session.other && rows[1].window == session.root);
  const auto& newest = std::get<AttemptRun>(rows[0].detail).first;
  CHECK(newest.stop == AttemptStop::sample_limit && newest.revision == 9 && newest.attempt == 1);
  CHECK(std::get<AttemptRun>(rows[1].detail).first.revision == 8 && !observer.latest(first));
  first.draw_frame();
  CHECK(!observer.take_missed_attempt());
  session.trace_control(TraceControl::pause);
  for (std::size_t i = 1; i <= Timeline::capacity + 2; ++i) {
    observer.set_resource_revision(i);
    first.draw_frame();
  }
  session.trace_control(TraceControl::older);
  CHECK(session.timeline.paused() && session.timeline.offset() == 1 && rows.size() == Timeline::capacity);
  const auto& oldest = std::get<AttemptRun>(rows.back().detail).first;
  CHECK(oldest.dropped == 2 && oldest.revision == 3);
  CHECK(std::get<AttemptRun>(rows[0].detail).first.revision == Timeline::capacity + 2);
  first.draw_frame();
  CHECK(!observer.take_missed_attempt());
  session.trace_control(TraceControl::pause);
  first.draw_frame();
  session.trace_control(TraceControl::home);
  CHECK(!session.timeline.paused() && !session.timeline.offset());
  CHECK(std::get<AttemptRun>(rows.back().detail).first.dropped == 0);
  session.trace_control(TraceControl::close);
  first.draw_frame();
  CHECK(rows.empty() && !observer.take_missed_attempt());
  return true;
}
} // namespace

int main() {
  if (!labels()) return 1;
  if (!history()) return 2;
  if (!admission_storm()) return 4;
  return controls() ? 0 : 3;
}

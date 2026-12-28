#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/panel.hpp"
#include "../../examples/inspector/panel_async.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
using Change = DispatchInvalidation;
constexpr WindowRuntimeId a{7}, b{9};
static_assert(std::is_trivially_copyable_v<Entry>);
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool labels() {
  AsyncInvalidation row{a, AsyncOrigin::deferred, 0, 15, Change::layout, 3, 0};
  CHECK(async_lines(row).first == "Deferred    Callback #15");
  CHECK(async_lines(row).second == "Requested: layout    r3");
  row.origin = AsyncOrigin::entity;
  CHECK(async_lines(row).first == "Entity    Callback #15");
  row.source_id = 9;
  row.origin = AsyncOrigin::task;
  CHECK(async_lines(row).first == "Task #9    Callback #15");
  row.origin = AsyncOrigin::io;
  CHECK(async_lines(row).first == "I/O #9    Callback #15");
  row.origin = AsyncOrigin::animation;
  row.invalidation = Change::render;
  CHECK(async_lines(row).first == "Animation #9    Callback #15");
  CHECK(async_lines(row).second == "Requested: render    r3");
  row.origin = AsyncOrigin::timer;
  row.invalidation = Change::paint;
  row.dropped = 4;
  Session session;
  session.root = a;
  session.other = b;
  session.trace_control(TraceControl::open);
  CHECK(session.timeline.record(row));
  PaintList list;
  Panel(session).paint(list, {840, 588});
  std::string text;
  for (const auto& command : list.commands()) {
    CHECK(command.kind != PaintCommandKind::image);
    if (command.kind == PaintCommandKind::text) text += command.text.content + "\n";
  }
  CHECK(text.contains("Async request") && text.contains("Timer #9    Callback #15"));
  CHECK(text.contains("Requested: paint    r3    Earlier requests lost: 4") && !text.contains("Presented"));
  return true;
}

bool history() {
  Timeline log;
  AsyncInvalidation row{a, AsyncOrigin::deferred, 0, 1, Change::paint, 2, 0};
  CHECK(!log.record(row));
  log.open(a, b);
  CHECK(!log.record(AsyncInvalidation{{41}, AsyncOrigin::deferred, 0, 1, Change::paint, 2, 0}));
  CHECK(!log.record(AsyncInvalidation{a, AsyncOrigin::deferred, 0, 0, Change::paint, 2, 0}));
  CHECK(!log.record(AsyncInvalidation{a, AsyncOrigin::deferred, 0, 1, Change::none, 2, 0}));
  CHECK(log.record(MissedAttempt{a, 1, 1, 2, AttemptStop::not_ready, 0}));
  CHECK(log.record(row));
  CHECK(log.record(MissedAttempt{a, 1, 2, 2, AttemptStop::not_ready, 0}));
  const auto& entries = log.entries();
  CHECK(entries.size() == 3 && std::holds_alternative<AsyncInvalidation>(entries[1].detail));
  for (std::size_t i = 0; i < Timeline::capacity; ++i) CHECK(log.record(row));
  CHECK(entries.size() == Timeline::capacity && entries.back().sequence == 4);
  log.scroll(1);
  CHECK(!log.record(row));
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
  TimerId timer{};
  const auto tick = [&] {
    first.window().with_context([&](const ViewContext& cx) {
      timer = cx.schedule_timer(1, [&](const ViewContext& later) {
        later.request_paint();
        second.window().request_layout();
      });
    });
    app.advance_time_until_parked(1);
  };
  tick();
  CHECK(timer.value && !observer.take_async_invalidation());
  session.trace_control(TraceControl::open);
  observer.set_resource_revision(1);
  first.draw_frame();
  observer.set_resource_revision(2);
  tick();
  observer.set_resource_revision(3);
  second.draw_frame();
  session.trace_control(TraceControl::pause);
  CHECK(rows.size() >= 4 && std::get<AttemptRun>(rows.front().detail).first.revision == 3);
  CHECK(std::get<AttemptRun>(rows.back().detail).first.revision == 1);
  std::uint64_t previous = 0, invocation = 0;
  unsigned requests = 0;
  for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
    if (const auto* event = std::get_if<AsyncInvalidation>(&it->detail)) {
      CHECK(event->order > previous && event->origin == AsyncOrigin::timer && event->source_id == timer.value);
      CHECK(event->revision == 2 && event->invocation && (!invocation || invocation == event->invocation));
      CHECK(it->window == (requests ? session.other : session.root));
      CHECK(event->invalidation == (requests ? Change::layout : Change::paint));
      previous = event->order;
      invocation = event->invocation;
      ++requests;
    } else {
      const auto& attempt = std::get<AttemptRun>(it->detail).first;
      CHECK(attempt.order > previous);
      previous = attempt.order;
    }
  }
  CHECK(requests == 2);
  const auto frozen = rows.front().sequence;
  tick();
  CHECK(!observer.take_async_invalidation());
  session.trace_control(TraceControl::pause);
  session.trace_control(TraceControl::home);
  CHECK(rows.front().sequence == frozen);
  tick();
  session.trace_control(TraceControl::older);
  CHECK(session.timeline.paused() && rows.front().sequence >= frozen + 2);
  unsigned resumed = 0;
  for (const auto& entry : rows)
    if (const auto* row = std::get_if<AsyncInvalidation>(&entry.detail); row && row->source_id == timer.value) ++resumed;
  CHECK(resumed == 2);
  session.trace_control(TraceControl::pause);
  session.trace_control(TraceControl::close);
  tick();
  CHECK(rows.empty() && !observer.take_async_invalidation());
  return true;
}
} // namespace

int main() { return labels() && history() && controls() ? 0 : 1; }

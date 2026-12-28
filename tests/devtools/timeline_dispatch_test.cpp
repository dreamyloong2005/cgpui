#include "../../examples/inspector/panel_dispatch.hpp"
#include "../../examples/inspector/session.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <iostream>
#include <string_view>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
constexpr WindowRuntimeId a{1}, b{2}, tool{3};
static_assert(std::is_trivially_copyable_v<HandlerReturn>);
static_assert(Timeline::step_limit == 32);
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool returns() {
  Timeline log;
  const auto& rows = log.entries();
  log.open(a, b);
  const ViewInputState idle{}, focused{.focused = true};
  const EventDispatchRecord e{.sequence = 71, .view_id = {6}, .event_kind = EventKind::keyboard_key,
      .route = {.target_element_id = ElementId{4}, .element_ancestry = {{4}, {2}, {1}}}};
  CHECK(log.record(a, e, &idle));
  CHECK(dispatch_lines(std::get<Dispatch>(rows.front().detail)).second.contains("N/A"));
  CHECK(dispatch_lines(std::get<Dispatch>(rows.front().detail)).first.contains("Request: N/A"));
  DispatchTrace trace{.steps = {
      {DispatchStage::action, ElementId{4}, {}, ActionScope::focused_element,
       EventResult::cancelled_event(), DispatchInvalidation::paint, 0},
      {DispatchStage::target, ElementId{4}, {}, {}, {}, DispatchInvalidation::layout, 1050},
      {DispatchStage::bubble, ElementId{1}, {}, {}, {}, DispatchInvalidation::none, 999},
      {DispatchStage::view, {}, ViewId{6}, {}, {}, DispatchInvalidation::none, 1234567}},
      .invalidation = DispatchInvalidation::render};
  CHECK(!log.record(tool, e, &focused, &trace));
  CHECK(log.record(a, e, &focused, &trace));
  trace.steps.clear();
  CHECK(rows.size() == 7 && std::get<InputChange>(rows[0].detail).observed_at == rows[1].sequence);
  const auto& event = std::get<Dispatch>(rows[1].detail);
  CHECK(!event.consumed && !event.cancelled && event.steps == 4 && !event.truncated);
  CHECK(event.invalidation == DispatchInvalidation::render && dispatch_lines(event).first.contains("Request: render"));
  CHECK(rows[1].sequence == 6 && event.depth == 3);
  for (std::size_t i = 2; i <= 5; ++i) {
    const auto& handler = std::get<HandlerReturn>(rows[i].detail);
    CHECK(rows[i].window == a && handler.dispatch_sequence == 6 && handler.ordinal == 6 - i);
  }
  const auto action = dispatch_lines(std::get<HandlerReturn>(rows[5].detail));
  CHECK(action.title == std::string_view("Action handler") && action.first.starts_with("Focused element #4"));
  CHECK(action.first.ends_with("Wall (incl.): 0 ns") && action.second.contains("Request: paint"));
  CHECK(action.second.contains("Event #6") && action.second.contains("Return 1") && action.second.contains("cancelled"));
  const auto target = dispatch_lines(std::get<HandlerReturn>(rows[4].detail));
  CHECK(target.first.ends_with("1.050 us") && target.second.contains("Request: layout"));
  const auto bubble = dispatch_lines(std::get<HandlerReturn>(rows[3].detail));
  CHECK(bubble.first.starts_with("Element #1") && bubble.first.ends_with("999 ns"));
  CHECK(bubble.second.contains("Request: none"));
  const auto view = dispatch_lines(std::get<HandlerReturn>(rows[2].detail));
  CHECK(view.first.starts_with("View #6") && view.first.ends_with("1.234 ms"));
  CHECK(dispatch_lines(HandlerReturn{1, 1, {DispatchStage::scroll}}).first.ends_with("Wall (incl.): N/A"));
  auto long_call = std::get<HandlerReturn>(rows[2].detail);
  long_call.step.elapsed_ns = 1'002'003'004ULL;
  CHECK(dispatch_lines(long_call).first.ends_with("1.002 s"));
  return true;
}

bool bounds() {
  Timeline log;
  const auto& rows = log.entries();
  log.open(a, b);
  DispatchTrace trace{.steps = {{DispatchStage::action, {}, {}, ActionScope::app, {}}}, .truncated = true};
  CHECK(log.record(b, {}, nullptr, &trace));
  CHECK(dispatch_lines(std::get<Dispatch>(rows[0].detail)).second.contains("truncated"));
  trace.truncated = false;
  trace.steps.resize(Timeline::step_limit + 1, {DispatchStage::click_target, ElementId{4}, {}, {}, {}});
  trace.steps.back().stage = DispatchStage::click_bubble;
  trace.invalidation = trace.steps.back().invalidation = DispatchInvalidation::layout;
  CHECK(log.record(b, {}, nullptr, &trace) && rows.size() == 35);
  CHECK(std::get<Dispatch>(rows[0].detail).steps == 32 && std::get<Dispatch>(rows[0].detail).truncated);
  CHECK(std::get<Dispatch>(rows[0].detail).invalidation == DispatchInvalidation::layout);
  CHECK(std::get<HandlerReturn>(rows[1].detail).step.stage == DispatchStage::click_target);
  trace.steps.pop_back();
  CHECK(log.record(a, {}, nullptr, &trace) && !std::get<Dispatch>(rows[0].detail).truncated);
  for (std::size_t i = 0; i < Timeline::capacity - Timeline::step_limit; ++i) CHECK(log.record(b, {}));
  CHECK(rows.size() == Timeline::capacity);
  const auto& clipped = std::get<Dispatch>(rows[Timeline::capacity - Timeline::step_limit].detail);
  CHECK(!clipped.truncated && clipped.history_clipped && dispatch_lines(clipped).second.contains("older rows lost"));
  CHECK(std::get<HandlerReturn>(rows.back().detail).ordinal == 2);
  log.close();
  CHECK(rows.empty());
  return true;
}

class Host final : public View {
 public:
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override { runtime = &cx.runtime; return {}; }
  void paint(PaintList&, Size) override {}
};

bool controls() {
  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  Session session;
  session.root = host.runtime_id();
  session.other = app.open_window({}, std::make_unique<Host>()).runtime_id();
  session.observer = std::make_unique<FrameObserver>(runtime);
  auto enabled = [&] {
    bool saw = false;
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord&) {
      saw = session.observer->dispatch_trace(cx) != nullptr;
    });
    host.dispatch_keystroke(KeyboardKey{.key_code = 39});
    runtime.set_after_event_callback({});
    return saw;
  };
  CHECK(!enabled());
  session.trace_control(TraceControl::open);
  CHECK(enabled());
  session.trace_control(TraceControl::older);
  session.trace_control(TraceControl::home);
  CHECK(!enabled());
  session.trace_control(TraceControl::pause);
  CHECK(enabled());
  session.trace_control(TraceControl::pause);
  CHECK(!enabled());
  session.trace_control(TraceControl::pause);
  session.trace_control(TraceControl::close);
  CHECK(!enabled());
  session.observer.reset();
  session.trace_control(TraceControl::close);
  return true;
}
} // namespace

int main() {
  if (!returns()) return 1;
  if (!bounds()) return 2;
  return controls() ? 0 : 3;
}

#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "observation/timing_internal.hpp"

#include <chrono>
#include <type_traits>

namespace {
using namespace cgpui;
using readiness_test::Fixture;
using Clock = std::chrono::steady_clock;
static_assert(std::is_trivially_copyable_v<UiTimings>);

bool intervals() {
  detail::UiClock timer;
  if (timer.result()) return false;
  timer.enable();
  UiTimings lower;
  for (auto field : {&UiTimings::build_ns, &UiTimings::layout_ns,
                     &UiTimings::paint_ns, &UiTimings::submit_ns}) {
    if (timer.result()) return false;
    timer.begin();
    const auto start = Clock::now();
    const auto elapsed = Clock::now() - start;
    lower.*field = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
    timer.end(field);
  }
  const auto times = timer.result();
  return times && times->build_ns >= lower.build_ns && times->layout_ns >= lower.layout_ns &&
         times->paint_ns >= lower.paint_ns && times->submit_ns >= lower.submit_ns;
}

bool lifecycle(bool child) {
  Fixture f;
  FrameObserver observer(f.runtime);
  const int result = f.run([&] {
    const auto target = child ? f.open_child() : f.app.root;
    if (!target) return;
    const auto id = f.id(target);
    const auto draw = [&] {
      f.paint(target);
      return observer.latest(id);
    };
    const auto first = draw();
    f.require(first && !first->ui_timings, "timing must default to off");
    target->on_present = [&] { observer.set_ui_timing(true); };
    const auto late = draw();
    f.require(late && !late->ui_timings, "cannot enable partway through a draw");

    Clock::time_point present;
    target->on_present = [&] {
      present = Clock::now();
      observer.set_ui_timing(true); // No change.
      f.require(!observer.latest(id), "timing must not publish before present");
    };
    const auto begin = Clock::now();
    const auto timed = draw();
    if (!f.require(timed && timed->ui_timings && timed->key.present_sequence == 3 &&
                   timed->statistics.present_count == 1, "completed sample")) return;
    const auto& t = *timed->ui_timings;
    const auto span = std::chrono::duration_cast<std::chrono::nanoseconds>(present - begin).count();
    f.require(span >= 0 && t.build_ns + t.layout_ns + t.paint_ns + t.submit_ns <=
                  static_cast<std::uint64_t>(span), "overlapping or out-of-frame timing");

    target->on_present = [&] {
      observer.set_ui_timing(false);
      observer.set_ui_timing(true);
    };
    const auto interrupted = draw();
    f.require(interrupted && !interrupted->ui_timings && timed->ui_timings,
              "restarted session must reject in-flight times, not mutate old samples");
    target->outcomes = {ErrorCode::frame_not_ready};
    f.require(!draw(), "not-ready attempt leaked timing");
    target->present_error = ErrorCode::renderer_recovery_pending;
    f.require(!draw(), "failed present leaked timing");
    target->present_error.reset();
    const auto recovered = draw();
    f.require(recovered && recovered->key.present_sequence == 5 && recovered->ui_timings,
              "timing must recover on the next successful draw");

    observer.set_ui_timing(false);
    const auto disabled = draw();
    f.require(disabled && !disabled->ui_timings && !f.errors, "timing opt-out");
  });
  return !result && !f.failure;
}

bool reentrant() {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_ui_timing(true);
  const int result = f.run([&] {
    const auto& root = f.app.root;
    const auto child = f.open_child();
    if (!child) return;
    root->on_present = [&] { f.paint(child); };
    f.paint(root);
    auto a = observer.latest(f.id(root)), b = observer.latest(f.id(child));
    f.require(a && a->ui_timings && b && b->ui_timings && a->key.window != b->key.window,
              "nested windows must each publish timing");

    root->on_present = [&] {
      observer.set_resource_revision(42);
      f.require(f.runtime.try_draw_frame().has_value(), "nested draw failed");
    };
    f.paint(root);
    const auto nested = observer.latest(f.id(root));
    f.require(nested && nested->ui_timings && nested->resource_revision == 42 &&
              nested->key.present_sequence == 2, "stale outer frame replaced nested timing");
    root->on_present = [&] { observer.exclude_window(f.id(root)); };
    f.paint(root);
    f.require(!observer.latest(f.id(root)) && observer.latest(f.id(child)) == b,
              "excluded frame must not publish or discard another window's sample");
  });
  return !result && !f.failure;
}
} // namespace

int main() {
  if (!lifecycle(false) || !lifecycle(true)) return 1;
  if (!reentrant()) return 2;
  if (!intervals()) return 3;
  return 0;
}

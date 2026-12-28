#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <type_traits>

namespace {
using namespace cgpui;
using readiness_test::Fixture;
static_assert(std::is_trivially_copyable_v<MissedAttempt>);

bool recovery(bool child) {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_attempt_limit(4);
  const int result = f.run([&] {
    const auto target = child ? f.open_child() : f.app.root;
    if (!target) return;
    const auto id = f.id(target);
    f.paint(target);
    const auto first = observer.latest(id);
    if (!f.require(first && first->key.present_sequence == 1, "first sample")) return;
    observer.set_resource_revision(17);
    auto ticket = observer.request_capture(f.runtime, id);
    target->outcomes = {ErrorCode::frame_not_ready, ErrorCode::renderer_recovery_pending};
    f.paint(target);
    f.require(!observer.latest(id) && ticket.status() == CaptureStatus::pending &&
              !ticket.pixels(), "admission must defer readback without borrowing an old frame");
    f.paint(target);
    f.require(!observer.latest(id) && ticket.status() == CaptureStatus::failed &&
              !ticket.frame() && !ticket.pixels(), "begin failure must reject the ticket");
    target->present_error = ErrorCode::renderer_recovery_pending;
    target->on_present = [&] { observer.set_resource_revision(21); };
    f.paint(target);
    f.require(!observer.latest(id) && observer.status(id) == ObservationStatus::failed &&
              f.after_frames == 1, "failed present must not publish");
    target->present_error.reset();
    f.paint(target);
    const auto recovered = observer.latest(id);
    f.require(recovered && recovered->key.present_sequence == 2 && recovered->resource_revision == 21 &&
              f.after_frames == 2 && !f.errors, "misses cannot consume successful frame numbers");

    std::uint64_t number = 2;
    for (auto expected : {AttemptStop::not_ready, AttemptStop::render, AttemptStop::present}) {
      const auto miss = observer.take_missed_attempt();
      f.require(miss && miss->stop == expected && miss->window == id && miss->attempt == number &&
                miss->generation == first->key.generation && miss->revision == 17 &&
                !miss->dropped, "wrong window, checkpoint, order or draw-time revision");
      ++number;
    }

    target->resize_outcomes = {ErrorCode::renderer_recovery_pending, ErrorCode::renderer_recovery_pending};
    f.app.emit(target, WindowResized{.size = {200, 100}, .scale = DpiScale{1}});
    f.paint(target);
    const auto resize = observer.take_missed_attempt();
    f.require(resize && resize->stop == AttemptStop::before_stage && resize->attempt == 6 &&
              resize->revision == 21 && !observer.take_missed_attempt(), "pending resize retry");
  });
  return !result && !f.failure;
}

bool observation_limit() {
  Fixture f;
  FrameObserver observer(f.runtime, {.max_nodes = 0});
  observer.set_attempt_limit(1);
  f.runtime.set_after_render_callback([](const auto& context, const auto&) {
    FrameObserver::tag(context, ElementId{1}, "private");
  });
  const int result = f.run([&] {
    f.paint(f.app.root);
    auto miss = observer.take_missed_attempt();
    const auto id = f.id(f.app.root);
    f.require(miss && miss->stop == AttemptStop::sample_limit && !observer.latest(id) &&
              observer.status(id) == ObservationStatus::limit_exceeded && f.after_frames == 1 &&
              !observer.take_missed_attempt(), "successful present with rejected sample");
  });
  return !result && !f.failure;
}

bool teardown(bool fatal) {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_attempt_limit(1);
  const int result = f.run([&] {
    if (fatal) f.app.root->present_error = ErrorCode::frame_acquisition_failed;
    else f.app.root->on_present = [&] { f.app.emit(f.app.root, WindowCloseRequested{}); };
    f.paint(f.app.root);
  });
  const auto miss = observer.take_missed_attempt();
  return f.require(result == int(fatal) && f.errors == unsigned(fatal) && !f.after_frames &&
                   miss && miss->stop == (fatal ? AttemptStop::present : AttemptStop::after_present) &&
                   !observer.latest(miss->window) && !observer.take_missed_attempt(),
                   "keep metadata, not a frame, after fatal error or quit during present");
}
} // namespace

int main() {
  if (!recovery(false) || !recovery(true)) return 1;
  if (!observation_limit()) return 2;
  if (!teardown(false) || !teardown(true)) return 3;
  return 0;
}

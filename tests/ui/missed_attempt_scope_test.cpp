#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/ui/observation/observer.hpp"

namespace {
using namespace cgpui;
using readiness_test::Fixture;

bool history() {
  Fixture f;
  FrameObserver observer(f.runtime);
  const int result = f.run([&] {
    const auto& root = f.app.root;
    root->present_error = ErrorCode::frame_retry_required;
    const auto miss = [&] { f.require(!f.runtime.try_draw_frame(), "expected failed present"); };
    miss();
    f.require(!observer.take_missed_attempt(), "history must default to off");
    root->on_present = [&] { observer.set_attempt_limit(2); };
    miss();
    f.require(!observer.take_missed_attempt(), "opt in cannot recover an in-flight draw");
    miss();
    root->on_present = [&] {
      observer.set_attempt_limit(0);
      observer.set_attempt_limit(2);
    };
    miss();
    f.require(!observer.take_missed_attempt(), "cleared or in-flight history escaped a restart");
    observer.set_attempt_limit(1000);
    for (int i = 0; i < 131; ++i) miss();
    observer.set_attempt_limit(MissedAttempt::max_entries); // Same effective capacity.
    for (int i = 0; i < 128; ++i) {
      const auto row = observer.take_missed_attempt();
      f.require(row && row->attempt == std::uint64_t(8 + i) && row->dropped == (i == 0 ? 3u : 0u),
                "bounded history must report loss once and drain oldest first");
    }
    f.require(!observer.take_missed_attempt(), "history exceeds hard limit");
    observer.set_attempt_limit(1);
    miss();
    miss();
    observer.set_attempt_limit(2);
    miss();
    const auto reset = observer.take_missed_attempt();
    f.require(reset && !reset->dropped && !observer.take_missed_attempt(), "stale drops after change");
  });
  return !result && !f.failure;
}

bool isolation() {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_attempt_limit(8);
  const int result = f.run([&] {
    const auto& root = f.app.root;
    const auto child = f.open_child();
    if (!child) return;
    child->outcomes = {ErrorCode::frame_not_ready};
    root->present_error = ErrorCode::frame_retry_required;
    root->on_present = [&] { f.paint(child); };
    f.require(!f.runtime.try_draw_frame(), "outer present");
    const auto a = observer.take_missed_attempt(), b = observer.take_missed_attempt();
    f.require(a && b && a->window == f.id(child) && b->window == f.id(root) &&
              a->stop == AttemptStop::not_ready && b->stop == AttemptStop::present &&
              a->generation != b->generation && a->attempt == 1 && b->attempt == 1,
              "independent windows in completion order");

    root->on_present = [&] {
      root->outcomes = {ErrorCode::frame_acquisition_failed};
      f.require(!f.runtime.try_draw_frame(), "nested begin");
    };
    f.require(!f.runtime.try_draw_frame(), "superseded present");
    const auto nested = observer.take_missed_attempt();
    f.require(nested && nested->attempt == 3 && nested->stop == AttemptStop::render &&
              !observer.take_missed_attempt(), "outer draw must not overwrite nested draw");
    child->on_present = [&] { f.app.emit(child, WindowCloseRequested{}); };
    f.paint(child);
    f.require(child->presents == 1 && !observer.take_missed_attempt(), "retired child");
    root->on_present = [&] { observer.exclude_window(f.id(root)); };
    f.require(!f.runtime.try_draw_frame() && !f.runtime.try_draw_frame() &&
              !observer.take_missed_attempt(), "in-flight and future excluded windows");
  });
  return !result && !f.failure;
}
} // namespace

int main() {
  if (!history()) return 1;
  if (!isolation()) return 2;
  return 0;
}

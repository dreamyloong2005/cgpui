// Headless SDK consumer. No source checkout, devtools, display or GPU required.
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/runtime_window_options.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <memory>

namespace {
using namespace cgpui;

class Scene final : public View {
 public:
  void paint(PaintList&, Size) override {}
};

bool exercise() {
  TestApp app;
  const auto open = [&] {
    return app.open_window(WindowOptions{}.size(320, 160), std::make_unique<Scene>());
  };
  auto first = open(), second = open();
  const auto a = first.runtime_id(), b = second.runtime_id();
  if (!a.value || !b.value || a == b) return false;
  std::shared_ptr<const FrameSample> retained;
  {
    FrameObserver observer(app);
    observer.set_resource_revision(7);
    observer.set_ui_timing(true);
    observer.set_async_limit(8);
    TimerId timer;
    first.window().with_context([&](const ViewContext& cx) {
      timer = cx.schedule_timer(1, [&](const ViewContext& tick) {
        tick.request_paint();
        second.window().request_layout();
      });
    });
    app.advance_time_until_parked(1);
    const auto one = observer.take_async_invalidation(), two = observer.take_async_invalidation();
    if (!timer.value || !one || !two || observer.take_async_invalidation() ||
        one->window != a || two->window != b || one->origin != AsyncOrigin::timer ||
        two->origin != one->origin || one->source_id != timer.value || two->source_id != timer.value ||
        !one->invocation || one->invocation != two->invocation || one->order >= two->order ||
        one->revision != 7 || two->revision != 7 || one->invalidation != DispatchInvalidation::paint ||
        two->invalidation != DispatchInvalidation::layout) return false;
    first.draw_frame();
    second.draw_frame();
    retained = observer.latest(first);
    const auto other = observer.latest(second);
    if (!retained || !other || !retained->ui_timings || !other->ui_timings ||
        retained->key.window != a || other->key.window != b || retained->resource_revision != 7 ||
        other->resource_revision != 7 || retained->key.session != other->key.session) return false;
  }
  // New session, default settings. The old immutable sample is still usable.
  FrameObserver fresh(app);
  if (fresh.latest(first)) return false;
  first.draw_frame();
  const auto current = fresh.latest(first);
  return current && !current->ui_timings && current->key.session != retained->key.session &&
         retained->ui_timings && retained->resource_revision == 7;
}
} // namespace

int main() {
  if (!exercise()) {
    std::cerr << "sdk_observation_consumer: observation contract failed\n";
    return 1;
  }
  std::cout << "sdk_observation_consumer: paired requests, UI timings and detachment verified\n";
  return 0;
}

#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <chrono>
#include <iostream>
#include <thread>

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;
struct Root final : View {
  void paint(PaintList&, Size) override {}
};

bool exercise(const WindowRuntimeContext& cx) {
  constexpr Demand tile{1, Priority::visible, 4, 4};
  // No drain between creation and destruction. Completed work awaiting
  // dispatch and work still in the worker pool must both be retired.
  for (unsigned round = 0; round != 64; ++round) {
    ImagePool pool({42});
    pool.update(cx, {&tile, 1}, [](Key, std::stop_token) -> ImageResult {
      return std::unexpected("unavailable");
    });
    if (pool.stats().jobs.started != 1) return false;
  }
  const auto until = std::chrono::steady_clock::now() + 5s;
  for (;;) {
    cx.runtime.drain_task_completions();
    const auto d = cx.diagnostics_snapshot();
    if (!d.task_pool_active_work_count && !d.task_pool_queued_work_count) {
      std::cout << "pool.close tasks=" << d.task_count << " groups=" << d.task_group_count
                << " cancelled=" << d.cancelled_task_count
                << " queued=" << d.queued_task_count << " work=" << d.task_pool_completed_work_count << '\n';
      return !d.task_count && !d.task_group_count && !d.queued_task_count && d.task_pool_completed_work_count == 64;
    }
    if (std::chrono::steady_clock::now() >= until) return false;
    std::this_thread::sleep_for(1ms);
  }
}
} // namespace

int main() {
  TestApp app;
  const auto w = app.open_window(WindowOptions{}, std::make_unique<Root>());
  bool passed = false;
  w.window().with_context([&](const WindowRuntimeContext& cx) { passed = exercise(cx); });
  return passed ? 0 : 1;
}

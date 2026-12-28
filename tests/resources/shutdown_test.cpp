#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;

struct Root final : View {
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  // Like an Application::run root view, the pool outlives the runtime.
  // Use a finite timeout so that a shutdown-order regression fails instead
  // of hanging the test process while the runtime joins this worker.
  std::binary_semaphore started{0};
  std::atomic_bool stopped = false;
  std::stop_token shutdown;
  ImagePool images({42});
  {
    TestApp app;
    const auto w = app.open_window(WindowOptions{}, std::make_unique<Root>());
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      auto group = cx.create_task_group();
      shutdown = group.runtime_shutdown_token();
      (void)group.cancel();
      const Demand tile{1, Priority::visible, 16, 16};
      images.update(cx, {&tile, 1}, [&](Key, std::stop_token stop) -> ImageResult {
        std::mutex lock;
        std::condition_variable_any cv;
        std::unique_lock held(lock);
        started.release();
        cv.wait_for(held, stop, 5s, [] { return false; });
        stopped = stop.stop_requested();
        return std::unexpected("worker stopped");
      });
    });
    if (!shutdown.stop_possible() || shutdown.stop_requested() || !started.try_acquire_for(5s))
      return 1;
  }
  if (!stopped || !shutdown.stop_requested()) {
    std::cerr << "Shutdown joined the worker before notifying its loader\n";
    return 2;
  }
  return 0;
}

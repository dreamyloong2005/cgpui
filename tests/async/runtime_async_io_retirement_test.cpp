#include "popup_test_support.hpp"
#include "../../src/ui/runtime_async_io_internal.hpp"

#include <atomic>
#include <iostream>
#include <thread>

namespace cgpui {
struct AsyncIoHookTestAccess {
  static std::weak_ptr<detail::AsyncIoHookState> observe(const AsyncIoHook& hook) {
    return hook.state_;
  }
};
} // namespace cgpui

namespace {
using cgpui::AsyncIoHookTestAccess;

class Application final : public cgpui::PlatformApplication {
 public:
  cgpui::Result<std::unique_ptr<cgpui::PlatformWindow>> create_window(
      const cgpui::WindowDescriptor&, cgpui::PlatformEventCallback) override {
    return std::unique_ptr<cgpui::PlatformWindow>{};
  }
  void request_wakeup() override { ++wakeups; }
  int run() override { return 0; }
  void quit() override {}
  std::atomic<int> wakeups = 0;
};

int retire(cgpui::WindowRuntime& runtime) {
  for (int mode : {0, 1, 2}) {
    int called = 0;
    auto hook = runtime.create_async_io_hook([&](const auto&, const auto&) { ++called; });
    const auto state = AsyncIoHookTestAccess::observe(hook);
    if (state.expired()) return 1;
    if (mode != 1 && !hook.notify({})) return 2;
    if (mode != 0 && !hook.cancel()) return 3;
    runtime.drain_async_io_completions();
    if (called != (mode == 0) || (mode ? !hook.cancelled() : !hook.complete())) return 4;
    const bool detached = state.lock()->runtime == nullptr;
    hook = {};
    if (!state.expired()) return 5;
    if (!detached) return 6;
  }
  // A queued record owns its state even if the producer drops its last handle.
  int delivered = 0;
  auto dropped = runtime.create_async_io_hook([&](const auto&, const auto&) { ++delivered; });
  const auto state = AsyncIoHookTestAccess::observe(dropped);
  if (!dropped.notify({})) return 7;
  dropped = {};
  if (state.expired()) return 8;
  runtime.drain_async_io_completions();
  return delivered == 1 && state.expired() ? 0 : 9;
}

int cancel_local_batch(cgpui::WindowRuntime& runtime, cgpui::AsyncIoHook& survivor) {
  int delivered = 0;
  bool cancelled = false;
  auto low = runtime.create_async_io_hook(cgpui::TaskPriority::low,
      [&](const auto&, const auto&) { ++delivered; });
  const auto state = AsyncIoHookTestAccess::observe(low);
  survivor = runtime.create_async_io_hook(cgpui::TaskPriority::high,
      [&](const auto&, const auto&) {
        // Both completions have already left the registry's shared queue.
        std::thread worker([&] { cancelled = low.cancel(); });
        worker.join();
      });
  if (!low.notify({}) || !survivor.notify({})) return 10;
  runtime.drain_async_io_completions();
  if (!cancelled || !low.cancelled() || delivered != 0 || !survivor.complete()) return 11;
  low = {};
  return state.expired() ? 0 : 12;
}
} // namespace

int main() {
  Application app;
  int live = 0;
  popup_test::CountingView root(live);
  popup_test::Renderer renderer(true);
  cgpui::AsyncIoHook survivor;
  int result = 0;
  {
    cgpui::WindowRuntime runtime(app, root, [&](const auto&)
        -> cgpui::Result<cgpui::Renderer*> { return &renderer; });
    const int release = retire(runtime);
    const int batch = cancel_local_batch(runtime, survivor);
    if (release || batch) {
      std::cerr << "release=" << release << " batch=" << batch << '\n';
      result = release ? release : batch;
    }
    // Workers post to the application without consulting UI-owned window state.
    const auto before = app.wakeups.load();
    const auto noop = [](const auto&, const auto&) {};
    auto first = runtime.create_async_io_hook(noop);
    auto second = runtime.create_async_io_hook(noop);
    bool one = false, two = false;
    std::thread a([&] { one = first.notify({}) && !first.notify({}); });
    std::thread b([&] { two = second.notify({}) && !second.notify({}); });
    a.join();
    b.join();
    if (!one || !two || app.wakeups != before + 2) {
      std::cerr << "worker wakeups=" << app.wakeups - before << '\n';
      if (!result) result = 13;
    }
  }
  if (!survivor.complete() || survivor.cancel() || survivor.notify({})) return 14;
  return result;
}

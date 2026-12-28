#include "output_monitor.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <condition_variable>
#include <utility>

namespace lab::media {
using namespace std::chrono_literals;

OutputMonitor::OutputMonitor(OutputSource source, std::function<bool(DeviceList)> apply)
    : source_(std::move(source)), apply_(std::move(apply)) {}

OutputMonitor::~OutputMonitor() {
  if (worker_.joinable()) {
    worker_.request_stop();
    worker_.join();
  }
  (void)hook_.cancel();
}

void OutputMonitor::start(const cgpui::WindowRuntimeContext& cx) {
  if (worker_.joinable()) return;
  hook_ = arm(cx);
  if (hook_.active()) worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
}

cgpui::AsyncIoHook OutputMonitor::arm(const cgpui::WindowRuntimeContext& cx) {
  return cx.create_async_io_hook([weak = weak_from_this()](const auto& frame, const auto&) {
    if (auto self = weak.lock()) self->receive(frame);
  });
}

void OutputMonitor::publish(DeviceList list) {
  cgpui::AsyncIoHook notify;
  {
    std::lock_guard lock(mutex_);
    if (!pending_) notify = hook_;
    pending_.emplace(std::move(list));
  }
  // While the UI is busy, replace the single pending snapshot. No queue
  // of device lists, no window or picker access from this worker.
  if (notify.active()) (void)notify.notify({});
}

void OutputMonitor::receive(const cgpui::WindowRuntimeContext& cx) {
  auto next = arm(cx);
  DeviceList list;
  {
    std::lock_guard lock(mutex_);
    list = std::move(*pending_);
    pending_.reset();
    hook_ = std::move(next);
  }
  if (apply_(std::move(list))) cx.request_render();
}

void OutputMonitor::run(std::stop_token stop) {
  std::condition_variable_any retry;
  std::mutex delay;
  while (!stop.stop_requested()) {
    // Subscribe first: a change during enumeration must invalidate even
    // the first snapshot. The watcher never opens a playback stream.
    auto watch = source_.subscribe();
    while (watch && *watch && !stop.stop_requested()) {
      auto list = source_.enumerate();
      if (!list) break;
      if (stop.stop_requested()) return;
      publish(std::move(list));
      cgpui::media::Result<bool> changed;
      do {
        changed = (*watch)->wait(60s, stop);
      } while (changed && !*changed && !stop.stop_requested());
      if (!changed) break;
    }
    if (stop.stop_requested()) return;
    watch = std::unexpected(cgpui::media::Error::unavailable);
    publish(std::unexpected(cgpui::media::Error::unavailable));
    // Only failures retry. A healthy idle subscription never re-enumerates
    // on a timeout. Do not wait for another event from a dead connection.
    std::unique_lock lock(delay);
    retry.wait_for(lock, stop, 2s, [] { return false; });
  }
}

} // namespace lab::media

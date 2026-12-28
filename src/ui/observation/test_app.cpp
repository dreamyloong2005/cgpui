#include "cgpui/ui/observation/observer.hpp"
#include "../test_app_internal.hpp"

namespace cgpui {

FrameObserver::FrameObserver(const TestApp& app, ObservationLimits limits)
    : FrameObserver(app.state_->runtime, limits) {}

bool FrameObserver::observes(const TestAppWindow& window) const {
  return window.state_ && observes(window.state_->runtime);
}

CaptureTicket FrameObserver::request_capture(const TestAppWindow& window) {
  if (!observes(window)) return {};
  return request_capture(window.state_->runtime, window.runtime_id());
}

std::shared_ptr<const FrameSample> FrameObserver::latest(const TestAppWindow& window) const {
  if (!observes(window) || !window.active()) return {};
  return latest(window.runtime_id());
}

std::optional<EventDispatchRecord> FrameObserver::last_event(const TestAppWindow& window) const {
  if (!observes(window)) return {};
  const auto* record = window.state_->runtime.window_runtime_record(window.runtime_id());
  if (!record || !record->active) return {};
  return record->last_event_dispatch;
}

std::optional<ElementId> FrameObserver::hit_test(const TestAppWindow& window, Point point) const {
  if (auto frame = latest(window)) return hit_test(window.state_->runtime, frame->key, point);
  return {};
}

} // namespace cgpui

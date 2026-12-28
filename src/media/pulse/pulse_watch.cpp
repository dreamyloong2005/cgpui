#include "cgpui/media/pulse.hpp"
#include "pulse_connection_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
#include <chrono>
#include <stop_token>
#include <utility>

namespace cgpui::media::pulse {
namespace {
using namespace std::chrono_literals;

class Watch final : public OutputWatch {
 public:
  ~Watch() override;
  bool open();
  Result<bool> wait(std::chrono::milliseconds timeout, std::stop_token stop) override;

 private:
  bool step(int timeout, std::stop_token stop);
  static void event(pa_context*, pa_subscription_event_type_t type, std::uint32_t, void* owner) noexcept;
  static void subscribed(pa_context*, int success, void* owner) noexcept;

  Api api_;
  Connection client_{api_};
  decltype(&pa_context_set_subscribe_callback) set_callback_ = nullptr;
  decltype(&pa_context_subscribe) subscribe_ = nullptr;
  decltype(&pa_mainloop_prepare) prepare_ = nullptr;
  decltype(&pa_mainloop_poll) poll_ = nullptr;
  decltype(&pa_mainloop_dispatch) dispatch_ = nullptr;
  decltype(&pa_mainloop_wakeup) wakeup_ = nullptr;
  bool active_ = false, changed_ = false;
};

// Only this worker dispatches callbacks. Keep notifications even when they
// arrive in the same dispatch as the subscription acknowledgement.
void Watch::event(pa_context*, pa_subscription_event_type_t type, std::uint32_t, void* owner) noexcept {
  const auto facility = type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
  if (facility == PA_SUBSCRIPTION_EVENT_SINK || facility == PA_SUBSCRIPTION_EVENT_SERVER)
    static_cast<Watch*>(owner)->changed_ = true;
}

void Watch::subscribed(pa_context*, int success, void* owner) noexcept {
  static_cast<Watch*>(owner)->active_ = success != 0;
}

bool Watch::open() {
  if (!api_.load_common() ||
      !api_.bind(set_callback_, "pa_context_set_subscribe_callback") ||
      !api_.bind(subscribe_, "pa_context_subscribe") ||
      !api_.bind(prepare_, "pa_mainloop_prepare") ||
      !api_.bind(poll_, "pa_mainloop_poll") ||
      !api_.bind(dispatch_, "pa_mainloop_dispatch") ||
      !api_.bind(wakeup_, "pa_mainloop_wakeup") ||
      !client_.open()) return false;
  const auto mask = static_cast<pa_subscription_mask_t>(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER);
  set_callback_(client_.context(), event, this);
  auto* op = subscribe_(client_.context(), mask, subscribed, this);
  return client_.wait(op, nullptr) && active_;
}

Watch::~Watch() {
  auto* context = client_.context();
  if (!context) return;
  set_callback_(context, nullptr, nullptr);
  // Never wait for the server on teardown. This private connection also
  // drops all server-side subscriptions on disconnect.
  if (api_.context_get_state(context) == PA_CONTEXT_READY) {
    if (auto* op = subscribe_(context, PA_SUBSCRIPTION_MASK_NULL, nullptr, nullptr))
      api_.operation_unref(op);
  }
}

bool Watch::step(int timeout, std::stop_token stop) {
  auto* loop = client_.mainloop();
  if (prepare_(loop, timeout) < 0) return false;
  // prepare may drain a prior wakeup. Register afterwards so a stop that
  // raced prepare immediately wakes this poll, then finish the iteration.
  std::stop_callback interrupt(stop, [loop, wake = wakeup_]() noexcept { wake(loop); });
  return poll_(loop) >= 0 && dispatch_(loop) >= 0 &&
         api_.context_get_state(client_.context()) == PA_CONTEXT_READY;
}

Result<bool> Watch::wait(std::chrono::milliseconds timeout, std::stop_token stop) {
  if (timeout < 0ms || timeout > 60s) return std::unexpected(Error::unsupported);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + timeout;
  // Drain already queued events without blocking, including for wait(0ms).
  active_ = active_ && client_.dispatch(nullptr);
  while (active_ && !changed_ && !stop.stop_requested()) {
    const auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now());
    if (left <= 0ms) break;
    active_ = step(static_cast<int>(left.count()), stop);
  }
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!active_) return std::unexpected(Error::unavailable);
  return std::exchange(changed_, false);
}
} // namespace
} // namespace cgpui::media::pulse
#endif

namespace cgpui::media {

Result<std::unique_ptr<OutputWatch>> watch_pulse_devices() try {
#ifdef CGPUI_HAS_PULSE_HEADER
  auto watch = std::make_unique<pulse::Watch>();
  if (!watch->open()) return std::unexpected(Error::unavailable);
  return watch;
#else
  return std::unexpected(Error::unavailable);
#endif
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media

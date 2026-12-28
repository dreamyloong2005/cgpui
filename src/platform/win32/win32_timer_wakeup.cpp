#include "win32_timer_wakeup_internal.hpp"

#include <limits>

namespace cgpui {

Win32TimerWakeup::Win32TimerWakeup() : Win32TimerWakeup(&CreateThreadpoolTimer) {}

Win32TimerWakeup::Win32TimerWakeup(CreateTimer create_timer)
    : timer_(create_timer(&timer_callback, this, nullptr)),
      creation_error_(timer_ ? ERROR_SUCCESS : GetLastError()) {}

Result<void> Win32TimerWakeup::initialization_result() const {
  if (timer_) return {};
  return std::unexpected(Error{.code = ErrorCode::platform_initialization_failed,
      .message = "CreateThreadpoolTimer failed (Win32 error " + std::to_string(creation_error_) + ")"});
}

Win32TimerWakeup::~Win32TimerWakeup() {
  if (timer_ == nullptr) return;
  SetThreadpoolTimer(timer_, nullptr, 0, 0);
  WaitForThreadpoolTimerCallbacks(timer_, TRUE);
  CloseThreadpoolTimer(timer_);
}

void Win32TimerWakeup::set_thread_id(DWORD thread_id) {
  thread_id_.store(thread_id);
  if (thread_id != 0 && pending_.exchange(0)) {
    PostThreadMessageW(thread_id, cgpui_wakeup_message, 0, 0);
  }
}

void Win32TimerWakeup::request_now() { post_wakeup(immediate); }

void Win32TimerWakeup::request(std::uint64_t delay_ms) {
  if (timer_ == nullptr) return; // Failed owners are rejected before application exposure.
  const std::uint64_t maximum_delay =
      (std::numeric_limits<std::uint64_t>::max)() / 10'000;
  std::uint64_t bounded_delay = delay_ms == 0 ? 1 : delay_ms;
  if (bounded_delay > maximum_delay) bounded_delay = maximum_delay;
  const std::uint64_t ticks = bounded_delay * 10'000;
  ULARGE_INTEGER due_ticks{};
  due_ticks.QuadPart = 0 - ticks;
  FILETIME due{
      .dwLowDateTime = due_ticks.LowPart,
      .dwHighDateTime = due_ticks.HighPart,
  };
  SetThreadpoolTimer(timer_, &due, 0, 0);
}

void Win32TimerWakeup::cancel() {
  pending_.store(0);
  cancel_delayed();
}

void Win32TimerWakeup::cancel_delayed() {
  // Before run(), a timer and unrelated worker completions can share a
  // pending wake. Disarming the timer must not consume the worker's post.
  pending_.fetch_and(~delayed);
  if (timer_ != nullptr) SetThreadpoolTimer(timer_, nullptr, 0, 0);
}

void CALLBACK Win32TimerWakeup::timer_callback(
    PTP_CALLBACK_INSTANCE,
    void* context,
    PTP_TIMER) {
  static_cast<Win32TimerWakeup*>(context)->post_wakeup();
}

void Win32TimerWakeup::post_wakeup(unsigned source) {
  DWORD thread_id = thread_id_.load();
  if (thread_id == 0) {
    pending_.fetch_or(source);
    thread_id = thread_id_.load();
    if (thread_id == 0 || !pending_.exchange(0)) return;
  }
  PostThreadMessageW(thread_id, cgpui_wakeup_message, 0, 0);
}

} // namespace cgpui

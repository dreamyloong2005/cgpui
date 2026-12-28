#include "win32_timer_wakeup_internal.hpp"

int main() {
  MSG message{};
  (void)PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
  cgpui::Win32TimerWakeup timer;
  // A setup callback can post work and then cancel its last timer before
  // Win32Application::run binds the owner thread. Only the timer is cancelled.
  timer.request(60'000);
  timer.request_now();
  timer.request_now();
  timer.cancel_delayed();
  timer.set_thread_id(GetCurrentThreadId());
  const auto take_wake = [&] {
    return PeekMessageW(&message, nullptr, cgpui::cgpui_wakeup_message,
                        cgpui::cgpui_wakeup_message, PM_REMOVE);
  };
  if (!take_wake() || take_wake()) return 3;
  timer.request(10);
  const DWORD ready = MsgWaitForMultipleObjects(
      0, nullptr, FALSE, 1'000, QS_POSTMESSAGE);
  if (ready != WAIT_OBJECT_0 ||
      !PeekMessageW(
          &message,
          nullptr,
          cgpui::cgpui_wakeup_message,
          cgpui::cgpui_wakeup_message,
          PM_REMOVE)) {
    return 1;
  }

  timer.request(100);
  timer.cancel();
  const DWORD cancelled = MsgWaitForMultipleObjects(
      0, nullptr, FALSE, 150, QS_POSTMESSAGE);
  if (cancelled == WAIT_OBJECT_0 &&
      PeekMessageW(
          &message,
          nullptr,
          cgpui::cgpui_wakeup_message,
          cgpui::cgpui_wakeup_message,
          PM_REMOVE)) {
    return 2;
  }
  return 0;
}

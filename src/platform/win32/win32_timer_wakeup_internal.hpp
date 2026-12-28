#pragma once

#include "win32_internal.hpp"

#include <atomic>
#include <cstdint>

namespace cgpui {

class Win32TimerWakeup {
 public:
  using CreateTimer = decltype(&CreateThreadpoolTimer);
  Win32TimerWakeup();
  explicit Win32TimerWakeup(CreateTimer create_timer);
  [[nodiscard]] Result<void> initialization_result() const;
  ~Win32TimerWakeup();

  Win32TimerWakeup(const Win32TimerWakeup&) = delete;
  Win32TimerWakeup& operator=(const Win32TimerWakeup&) = delete;

  void set_thread_id(DWORD thread_id);
  void request_now();
  void request(std::uint64_t delay_ms);
  void cancel_delayed();
  void cancel();

 private:
  static void CALLBACK timer_callback(
      PTP_CALLBACK_INSTANCE,
      void* context,
      PTP_TIMER);
  static constexpr unsigned immediate = 1u, delayed = 2u;
  void post_wakeup(unsigned source = delayed);

  PTP_TIMER timer_ = nullptr;
  DWORD creation_error_ = ERROR_SUCCESS;
  std::atomic<DWORD> thread_id_ = 0;
  std::atomic_uint pending_ = 0;
};

} // namespace cgpui

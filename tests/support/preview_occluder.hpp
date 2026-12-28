#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace preview_layout {

// One per temporary host. Open and destroy on the host's UI thread.
class Occluder final {
 public:
  Occluder() noexcept;
  ~Occluder();
  Occluder(const Occluder&) = delete;
  Occluder& operator=(const Occluder&) = delete;

  [[nodiscard]] bool open(const RECT& bounds) noexcept;
  [[nodiscard]] HWND handle() const noexcept;
  [[nodiscard]] bool intact() const noexcept;
  void close() noexcept;

 private:
  HINSTANCE instance_{};
  ATOM atom_{};
  DWORD thread_{};
  HWND hwnd_{};
  RECT bounds_{};
};

} // namespace preview_layout

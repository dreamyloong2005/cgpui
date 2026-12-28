#pragma once

#include "cgpui/platform/native_surface.hpp"

#include <chrono>

struct wl_callback;

namespace inspector {

// Initial windows exchange only. The normal event loop dispatches callbacks;
// the host owns the request deadline and continues to poll the control pipe.
class PreviewReady {
 public:
  enum class Status { pending, ready, failed };
  PreviewReady() = default;
  ~PreviewReady();
  PreviewReady(const PreviewReady&) = delete;
  PreviewReady& operator=(const PreviewReady&) = delete;

  Status poll(const cgpui::NativeSurfaceHandle& a, const cgpui::NativeSurfaceHandle& b);
  void cancel_pending();

 private:
  enum class Stage { idle, frame, sync, complete };
  Stage stage_ = Stage::idle;
  wl_callback* callback_ = nullptr;
  std::chrono::steady_clock::time_point frame_limit_{};
  bool listen(wl_callback* callback);
  void release();
};

} // namespace inspector

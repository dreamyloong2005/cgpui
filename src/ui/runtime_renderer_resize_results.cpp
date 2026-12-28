#include "ui_internal.hpp"
#include "runtime_window_lifetime_internal.hpp"
#include "runtime_surface_extent_internal.hpp"
namespace cgpui {
Result<void> WindowRuntime::try_resize_surface(Size size, DpiScale scale) {
  const RuntimeWindowCallbackScope callback_scope(*this);
  auto& w = state_->windows;
  const auto id = w.root_window_runtime_id_;
  if (auto sink = state_->diagnostics.observation_.lock()) sink->resize(id);
  const bool restoring = runtime_surface_suspended(w.framebuffer_size_, w.scale_);
  w.framebuffer_size_ = size;
  w.scale_ = scale;
  w.viewport_size_ = to_logical_pixels(size, scale);
  if (auto* root_record = find_window_runtime_record(id)) {
    root_record->framebuffer_size = state_->windows.framebuffer_size_;
    root_record->viewport_size = w.viewport_size_;
    root_record->scale = scale;
    if (restoring) root_record->redraw_scheduled = false;
  }
  if (restoring) state_->scheduling.redraw_scheduled_ = false; // Hidden paints may never arrive.
  if (!w.renderer_) {
    w.surface_resizes_.clear(id);
    return {};
  }
  auto result = w.surface_resizes_.request(id, *w.renderer_, size, scale);
  if (runtime_surface_suspended(size, scale)) state_->scheduling.frame_readiness_.clear(*this, id);
  else if (restoring && result && !runtime_surface_suspended(w.framebuffer_size_, w.scale_)) schedule_redraw();
  return result;
}
} // namespace cgpui

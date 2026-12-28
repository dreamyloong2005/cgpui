#include "preview_ready.hpp"

#if defined(__linux__)
#include <wayland-client.h>
#endif

namespace inspector {

PreviewReady::~PreviewReady() { release(); }

void PreviewReady::cancel_pending() {
  release();
  if (stage_ != Stage::complete) stage_ = Stage::idle;
}

void PreviewReady::release() {
#if defined(__linux__)
  if (callback_) wl_callback_destroy(callback_);
#endif
  callback_ = nullptr;
}

#if defined(__linux__)
bool PreviewReady::listen(wl_callback* callback) {
  static const wl_callback_listener listener{
      [](void* data, wl_callback*, std::uint32_t) { static_cast<PreviewReady*>(data)->release(); }};
  callback_ = callback;
  if (callback_ && wl_callback_add_listener(callback_, &listener, this) == 0) return true;
  cancel_pending();
  return false;
}
#endif

PreviewReady::Status PreviewReady::poll(const cgpui::NativeSurfaceHandle& a,
                                        const cgpui::NativeSurfaceHandle& b) {
  const auto* child = std::get_if<cgpui::WaylandSurfaceHandle>(&b);
  const auto* root = std::get_if<cgpui::WaylandSurfaceHandle>(&a);
  if (!child && !root) return Status::ready;
  if (!child || !root || !root->display || root->display != child->display ||
      !root->surface || !child->surface || root->surface == child->surface) return Status::failed;
#if defined(__linux__)
  using namespace std::chrono;
  if (stage_ == Stage::complete) return Status::ready;
  if (stage_ == Stage::idle) {
    // Both windows have submitted. Ask for pacing on the secondary surface
    // without replacing its buffer, drawing again or blocking the UI thread.
    auto* surface = static_cast<wl_surface*>(child->surface);
    if (!listen(wl_surface_frame(surface))) return Status::failed;
    stage_ = Stage::frame;
    frame_limit_ = steady_clock::now() + milliseconds(250);
    wl_surface_commit(surface);
    return Status::pending;
  }
  if (stage_ == Stage::frame) {
    // A compositor need not send frame callbacks for hidden surfaces.
    if (callback_ && steady_clock::now() < frame_limit_) return Status::pending;
    release();
    // A sync sent at the original commit can complete before initial mapping.
    // Order this one after the pacing opportunity, on the same connection.
    if (!listen(wl_display_sync(static_cast<wl_display*>(root->display)))) return Status::failed;
    stage_ = Stage::sync;
    return Status::pending;
  }
  if (callback_) return Status::pending;
  stage_ = Stage::complete;
  return Status::ready;
#else
  return Status::failed;
#endif
}

} // namespace inspector

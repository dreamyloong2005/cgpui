#include "runtime_frame_readiness_test_support.hpp"

using namespace readiness_test;
using cgpui::ErrorCode;
using cgpui::WindowResized;

namespace {

// A native paint may already be queued when a window becomes iconic.
// Deliver that paint and extra OS paints; none may touch the old surface.
bool suspend_and_resume(bool child, cgpui::Size empty) {
  Fixture f;
  const auto result = f.run([&] {
    const auto window = child ? f.open_child() : f.app.root;
    if (!window) return;
    f.paint(window);
    if (!f.require(f.app.pump() && window->presents == 1, "first frame unavailable")) return;
    const auto resizes = window->resizes, paints = window->paints;
    const auto timers = f.app.timer_requests, frames = f.after_frames;
    f.app.enqueue(window);
    f.app.emit(window, WindowResized{.size = empty, .scale = {1}});
    f.app.emit(window, WindowResized{.size = empty, .scale = {1.5F}});
    if (!f.require(f.app.pump(), "paint loop while minimized")) return;
    f.paint(window);
    const auto redraws = window->redraws;
    f.app.advance(1000);
    if (!f.require(f.app.pump() && !f.app.wake_deadline && f.app.timer_requests == timers &&
        window->redraws == redraws && window->resizes == resizes && !f.errors && !f.app.quits,
        "a zero dimension caused resize, polling or fatal failure")) return;
    if (!f.require(window->paints == paints && window->begins == 1 && window->presents == 1 &&
        f.after_frames == frames, "suspended paint reached the view, renderer or frame callback")) return;

    f.app.emit(window, WindowResized{.size = {840, 520}, .scale = {2}});
    // No external paint or clock advance: restoration itself must rearm it.
    f.require(f.app.pump() && window->redraws == redraws + 1 && window->resizes == resizes + 1 &&
        window->last_resize_size.width == 840 && window->last_resize_size.height == 520 &&
        window->last_resize_scale.value == 2 && window->begins == 2 && window->paints > paints &&
        window->presents == 2 && f.after_frames == frames + 1 && !f.errors && !f.app.wake_deadline,
        "restore did not schedule a fresh frame with the newest size and scale");
  });
  return !result && !f.failure;
}

bool cancel_pending(bool child, bool resize) {
  Fixture f;
  const auto result = f.run([&] {
    const auto window = child ? f.open_child() : f.app.root;
    if (!window) return;
    if (resize) {
      window->resize_outcomes = {ErrorCode::renderer_recovery_pending};
      f.app.emit(window, WindowResized{.size = {320, 240}, .scale = {1}});
    } else {
      window->outcomes = {ErrorCode::frame_not_ready};
      f.paint(window);
    }
    if (!f.require(f.app.wake_deadline.has_value(), "pending work did not schedule a retry")) return;
    const auto attempts = window->begins, resizes = window->resizes, redraws = window->redraws;
    f.app.emit(window, WindowResized{.size = {0, 0}, .scale = {1}});
    if (!f.require(!f.app.wake_deadline, "suspension retained the old retry timer")) return;
    f.paint(window);
    f.app.advance(1000);
    if (!f.require(f.app.pump() && !f.app.wake_deadline && !window->presents &&
        window->begins == attempts && window->redraws == redraws && window->resizes == resizes &&
        !f.errors && !f.app.quits, "retired surface or readiness ticket retried while hidden")) return;

    // A fresh recovery on restore must still respect the renderer's
    // admission policy. Do not retry the pre-minimize size.
    window->resize_outcomes = {ErrorCode::renderer_recovery_pending, std::nullopt};
    f.app.emit(window, WindowResized{.size = {1024, 600}, .scale = {1.5F}});
    if (!f.require(window->resizes == resizes + 1 && window->begins == attempts &&
        window->last_resize_size.width == 1024 && f.app.wake_deadline.has_value(),
        "restored pending resize acquired a frame or lost its new wake")) return;
    f.app.advance(2);
    f.require(f.app.pump() && !f.app.wake_deadline && window->resizes == resizes + 2 &&
        window->last_resize_size.width == 1024 && window->last_resize_size.height == 600 &&
        window->last_resize_scale.value == 1.5F && window->begins == attempts + 1 &&
        window->presents == 1 && f.after_frames == 1 && !f.errors,
        "new resize retry did not recover the latest visible surface");
  });
  return !result && !f.failure;
}

bool preserve_peer(bool child) {
  Fixture f;
  const auto result = f.run([&] {
    const auto extra = f.open_child();
    if (!extra) return;
    const auto hidden = child ? extra : f.app.root;
    const auto peer = child ? f.app.root : extra;
    peer->outcomes = {ErrorCode::frame_not_ready};
    f.paint(peer);
    f.app.emit(hidden, WindowResized{.size = {0, 0}, .scale = {1}});
    f.app.advance(2);
    f.require(f.app.pump() && !f.errors && peer->begins == 2 && peer->presents == 1 &&
        !hidden->begins && !f.app.wake_deadline, "suspending one window cancelled its peer's wake");
  });
  return !result && !f.failure;
}
} // namespace

int main() {
  for (const bool child : {false, true}) {
    for (const auto size : {cgpui::Size{0, 0}, cgpui::Size{0, 200}, cgpui::Size{300, 0}})
      if (!suspend_and_resume(child, size)) return 1;
    if (!cancel_pending(child, true) || !cancel_pending(child, false)) return 2;
    if (!preserve_peer(child)) return 3;
  }
  return 0;
}

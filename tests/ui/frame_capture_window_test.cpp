#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <functional>
#include <utility>

namespace {
class Scene final : public cgpui::View {
 public:
  std::function<void()> during_render;
  cgpui::AnyElement render(cgpui::ViewContext&) override {
    if (auto next = std::exchange(during_render, {})) next();
    return {};
  }
  void paint(cgpui::PaintList&, cgpui::Size) override {}
};
} // namespace

int main() {
  using namespace cgpui;
  TestApp app;
  auto first = app.open_window(WindowOptions{}.size(40, 32), std::make_unique<Scene>());
  auto second = app.open_window(WindowOptions{}.size(40, 32), std::make_unique<Scene>());
  CaptureTicket retained;
  {
    FrameObserver observer(app);
    // TestApp normally dispatches redraw synchronously. While rendering, requests
    // must be queued for a subsequent draw, never attached to the in-flight frame.
    auto* scene = first.root_view_as<Scene>();
    CaptureTicket a, b, close;
    scene->during_render = [&] {
      a = observer.request_capture(first);
      b = observer.request_capture(second);
    };
    first.draw_frame();
    if (a.status() != CaptureStatus::pending || b.status() != CaptureStatus::pending ||
        a.id().request == b.id().request || a.id().earliest.window == b.id().earliest.window) return 1;
    first.draw_frame();
    if (a.status() != CaptureStatus::unsupported || !observer.latest(first) ||
        b.status() != CaptureStatus::pending) return 2;
    second.simulate_resize({64, 48}, {1});
    if (b.status() != CaptureStatus::invalidated) return 3;
    scene->during_render = [&] {
      close = observer.request_capture(second);
    };
    first.draw_frame();
    second.root_view_as<Scene>()->during_render = [&] {
      (void)second.dispatch_platform_event(WindowCloseRequested{});
    };
    second.draw_frame();
    if (close.status() != CaptureStatus::cancelled || close.frame() || close.pixels()) return 4;
    scene->during_render = [&] { retained = observer.request_capture(first); };
    first.draw_frame();
  }
  if (retained.status() != CaptureStatus::cancelled) return 5;
  FrameObserver limited(app, {.max_capture_bytes = 40 * 32 * 4 - 1});
  auto over = limited.request_capture(first);
  if (over.status() != CaptureStatus::limit_exceeded || over.pixels()) return 6;
  first.draw_frame();
  if (!limited.latest(first)) return 7;
  limited.exclude_window(first.runtime_id());
  first.draw_frame();
  return !limited.latest(first) && limited.request_capture(first).status() ==
      CaptureStatus::unavailable ? 0 : 8;
}

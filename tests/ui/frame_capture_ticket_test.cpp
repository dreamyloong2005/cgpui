#include "window_runtime_test_support.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cstdlib>
#include <functional>
#include <iostream>

namespace {
using namespace cgpui;
std::function<void()> exercise;

void check(bool value, const char* why) {
  if (!value) {
    std::cerr << why << '\n';
    std::exit(1);
  }
}

struct CaptureDevice {
  RendererFramePixels history;
  std::uint64_t generation = 1;
  int requests = 0;
  bool block_once = false;
  bool unsupported = false;
  bool fail = false;
  bool change_device = false;
  bool malformed = false;
  bool wrong_extent = false;
};

class FakeCapture final : public RenderFrame {
 public:
  explicit FakeCapture(CaptureDevice& device) : device_(device) {}
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  Result<void> request_pixel_capture() override {
    ++device_.requests;
    if (device_.unsupported) return RenderFrame::request_pixel_capture();
    armed_ = true;
    return {};
  }
  Result<void> present() override {
    if (device_.fail) return std::unexpected(Error{ErrorCode::frame_retry_required, "failure"});
    if (device_.change_device) ++device_.generation;
    if (armed_) {
      device_.history = RendererFramePixels{.width = device_.wrong_extent ? 2u : 4u,
          .height = device_.wrong_extent ? 4u : 2u,
          .rgba8 = std::vector<std::uint8_t>(device_.malformed ? 30 : 32, 123)};
    }
    return {};
  }

 private:
  CaptureDevice& device_;
  bool armed_ = false;
};

class CaptureRenderer final : public Renderer {
 public:
  CaptureDevice device;
  Result<void> resize(Size, DpiScale) override { return {}; }
  Result<std::unique_ptr<RenderFrame>> begin_frame() override {
    if (std::exchange(device.block_once, false))
      return std::unexpected(Error{ErrorCode::frame_not_ready, "wait"});
    return std::make_unique<FakeCapture>(device);
  }
  RendererBackendInfo backend_info() const override {
    return {.device_generation = device.generation};
  }
  const RendererFramePixels* last_frame_pixels() const override {
    ++reads;
    return &device.history;
  }
  mutable int reads = 0;
};
} // namespace

int main() {
  RuntimeFixture fixture;
  CaptureRenderer renderer;
  auto& device = renderer.device;
  WindowRuntime runtime(fixture.app, fixture.view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&renderer};
  });
  FrameObserver observer(runtime);
  const auto window = runtime.root_window_runtime_id();
  const auto request = [&] { return observer.request_capture(runtime, window); };
  check(request().status() == CaptureStatus::unavailable, "detached window");
  CaptureTicket outstanding;
  fixture.app.on_run = [] { exercise(); };
  exercise = [&] {
    // Hold platform redraws so each admission/present result can be driven separately.
    fixture.window.callback = {};
    check(runtime.try_resize_surface({4, 2}, {1}).has_value(), "surface");
    auto ticket = request();
    check(fixture.window.request_redraw_count > 0, "did not schedule redraw");
    check(ticket.status() == CaptureStatus::pending && ticket.id().earliest.window == window &&
          request().status() == CaptureStatus::busy, "one request per window");
    device.block_once = true;
    check(!runtime.try_draw_frame() && ticket.status() == CaptureStatus::pending &&
          !ticket.pixels() && !device.requests, "admission wait lost the request");
    check(runtime.try_draw_frame().has_value() && ticket.status() == CaptureStatus::ready &&
          ticket.frame() == observer.latest(window) && ticket.frame()->key == ticket.id().earliest &&
          ticket.pixels()->rgba8.front() == 123, "confirmed capture");
    device.history.rgba8.front() = 7;
    check(ticket.pixels()->rgba8.front() == 123, "borrowed renderer storage escaped");
    check(runtime.try_draw_frame().has_value() && renderer.reads == 1 && device.requests == 1,
          "unrequested readback");
    device.fail = true;
    auto failed = request();
    check(!runtime.try_draw_frame() && failed.status() == CaptureStatus::failed &&
          !failed.pixels() && !failed.frame() && renderer.reads == 1, "old image after failure");
    device.fail = false;
    device.unsupported = true;
    auto denied = request();
    check(runtime.try_draw_frame().has_value() && denied.status() == CaptureStatus::unsupported &&
          !denied.pixels() && renderer.reads == 1, "unsupported must not block presentation");
    device.unsupported = false;
    auto stale = request();
    check(runtime.try_resize_surface({4, 2}, {2}).has_value() &&
          stale.status() == CaptureStatus::invalidated, "scale change");
    auto changed = request();
    check(stale.id().surface_epoch != changed.id().surface_epoch, "epoch not advanced");
    device.change_device = true;
    check(runtime.try_draw_frame().has_value() && changed.status() == CaptureStatus::invalidated &&
          !changed.pixels() && renderer.reads == 1, "device change");
    device.change_device = false;
    auto malformed = request();
    device.malformed = true;
    check(runtime.try_draw_frame().has_value() && malformed.status() == CaptureStatus::failed &&
          !malformed.pixels(), "malformed pixels");
    device.malformed = false;
    auto wrong = request();
    device.wrong_extent = true;
    check(runtime.try_draw_frame().has_value() && wrong.status() == CaptureStatus::invalidated &&
          !wrong.pixels() && !wrong.frame(), "same byte count but wrong framebuffer");
    device.wrong_extent = false;
    const auto count = device.requests;
    (void)request();
    check(runtime.try_draw_frame().has_value() && device.requests == count,
          "orphaned request caused a readback");
    auto cancelled = request();
    cancelled.cancel();
    outstanding = request();
    check(cancelled.status() == CaptureStatus::cancelled &&
          outstanding.status() == CaptureStatus::pending, "cancel");
  };
  check(runtime.run({}, {.request_initial_redraw = false}) == 0, "runtime");
  exercise = {};
  check(outstanding.status() == CaptureStatus::cancelled, "root teardown");
  return 0;
}

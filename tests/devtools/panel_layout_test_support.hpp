#pragma once

#include "../ui/window_runtime_test_support.hpp"
#include "../../examples/inspector/panel.hpp"

#include <cmath>
#include <functional>
#include <stdexcept>

namespace {
using namespace cgpui;
using namespace inspector;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

// Only supply the capture transport. The actual views, layout, frame tickets,
// panel selection and paint commands are under test, not GPU readback.
class Frame final : public RenderFrame {
 public:
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  Result<void> request_pixel_capture() override { return {}; }
  Result<void> present() override { return {}; }
};

class Device final : public Renderer {
 public:
  Result<void> resize(Size, DpiScale) override { return {}; }
  Result<std::unique_ptr<RenderFrame>> begin_frame() override { return std::make_unique<Frame>(); }
  const RendererFramePixels* last_frame_pixels() const override { return &pixels_; }
 private:
  RendererFramePixels pixels_{.width = 400, .height = 240, .rgba8 = std::vector<std::uint8_t>(400 * 240 * 4)};
};

class Desktop final : public PlatformApplication {
 public:
  std::function<void()> exercise;
  std::vector<FakeWindow*> windows;
  Result<std::unique_ptr<PlatformWindow>> create_window(const WindowDescriptor& desc,
                                                        PlatformEventCallback callback) override {
    auto window = std::make_unique<FakeWindow>(WindowState{.framebuffer_size = desc.size, .scale = {1}});
    window->callback = std::move(callback);
    windows.push_back(window.get());
    return window;
  }
  Result<std::unique_ptr<PlatformWindow>> create_child_window(
      const WindowDescriptor& desc, PlatformWindow&, PlatformEventCallback callback) override {
    return create_window(desc, std::move(callback));
  }
  int run() override { exercise(); return 0; }
  void quit() override {}
};

bool close_to(float actual, float expected) { return std::abs(actual - expected) < 0.01F; }

template<class Exercise>
int run_layout_panel(Session& session, ObservationLimits limits, Exercise exercise) {
  Desktop desktop;
  auto scene = session.make_scene(false);
  std::vector<std::unique_ptr<Device>> devices;
  WindowRuntime runtime(desktop, *scene, [&](const RenderSurfaceDescriptor&) -> Result<Renderer*> {
    devices.push_back(std::make_unique<Device>());
    return devices.back().get();
  });
  int forwarded = 0;
  runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& record) {
    if (cx.window_runtime_id != session.tool && (record.event_kind == EventKind::pointer_button ||
        record.event_kind == EventKind::text_input || record.event_kind == EventKind::keyboard_key)) ++forwarded;
  });
  desktop.exercise = [&] {
    session.target = session.root = runtime.root_window_runtime_id();
    session.other = runtime.try_open_window(WindowOptions{}.size(400, 240), session.make_scene(true)).value().runtime_id;
    auto tool = std::make_unique<Panel>(session);
    auto& panel = *tool;
    session.tool = runtime.try_open_window(WindowOptions{}.size(840, 588), std::move(tool)).value().runtime_id;
    session.observer = std::make_unique<FrameObserver>(runtime, limits);
    session.observer->exclude_window(session.tool);
    auto& window = *desktop.windows.at(2);
    session.capture(runtime, false);
    window.request_redraw();
    exercise(runtime, desktop, panel, window, forwarded);
  };
  return runtime.run({.size = {400, 240}}, {.request_initial_redraw = false});
}
} // namespace

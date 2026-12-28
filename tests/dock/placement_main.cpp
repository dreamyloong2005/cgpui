// Explicit window-manager commands, not synthetic input or a physical-device test.
#include "placement_probe.hpp"
#include "../support/native_probe_loop.hpp"
#include "cgpui/prelude.hpp"
#if defined(_WIN32)
#include "../support/win32_desktop_test_support.hpp"
#endif

#include <iostream>

int main(int argc, char** argv) {
  using namespace cgpui;
  using State = PlatformWindowDisplayState;
  if (argc != 4) return 2;
  const std::string_view backend = argv[1], system = argv[2], mode = argv[3];
  State target;
  if (mode == "normal") target = State::normal;
  else if (mode == "minimized") target = State::minimized;
  else if (mode == "maximized") target = State::maximized;
  else if (mode == "fullscreen") target = State::fullscreen;
  else return 2;
#if defined(_WIN32)
  if (system != "win32" || (backend != "dx12" && backend != "vulkan")) return 2;
  cgpui_test::Win32DesktopTestLease lease(cgpui_test::DesktopTestAccess::try_exclusive);
  if (!lease.ready()) return 3;
#elif defined(__linux__)
  if (system != "x11" || backend != "vulkan") return 2;
#else
  if (system != "cocoa" || backend != "metal") return 2;
#endif
  auto app = Application::create();
  if (!app) return 3;
  dock_test::PlacementProbe probe(target);
  probe.system = system;
  probe.backend = backend;
  auto root = lab::dock::make_workspace(probe.workspace);
  WindowOptions window;
  window.title("Dock / Placement");
  lab::dock::native_desktop().prepare(window, {{48, 60}, {800, 440}}, nullptr);
  native_probe::Frames state;
  AppRunnerOptions options;
  native_probe::configure_probe_loop(options);
  options.window = window.to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    const auto timer = cx.runtime.schedule_repeating_timer(50, [&](const ViewContext& tick) {
      if (state.finished_now([&] { return probe.tick(tick); })) native_probe::stop_platform_probe(tick.application);
    });
    if (!timer.value) app->platform_application().quit();
  };
  std::cout << "dock.placement system=" << system << " backend=" << backend << " target=" << mode
            << " physical=unverified" << std::endl;
  const int result = app->run(*root, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (result || !state.passed()) {
    probe.diagnose();
    return 4;
  }
  std::cout << "dock.placement ok target=" << mode
            << " returned=normal reuse=ok bounds=ok viewport=ok tabs=5+1 undo=ok physical=unverified\n";
  return 0;
}

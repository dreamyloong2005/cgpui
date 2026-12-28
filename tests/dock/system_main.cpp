// Opt-in desktop regression. OS-delivered input is not physical input.
#include "system_probe.hpp"
#include "../support/native_probe_loop.hpp"
#include "cgpui/prelude.hpp"
#if defined(_WIN32)
#include "../support/win32_desktop_test_support.hpp"
#endif

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
  using namespace cgpui;
  if (argc < 3 || argc > 4) return 2;
  if (argc == 4 && (std::string_view(argv[2]) != "win32" ||
                    std::string_view(argv[3]) != "--close")) return 2;
  const std::string_view system = argv[2];
  const std::string_view backend = argv[1];
#if defined(_WIN32)
  if (system != "win32" || (backend != "dx12" && backend != "vulkan")) return 2;
  cgpui_test::Win32DesktopTestLease lease;
  if (!lease.ready()) return 3;
#elif defined(__linux__)
  if (system != "x11" || backend != "vulkan" || !std::getenv("CGPUI_DOCK_XVFB_PID")) return 2;
#else
  if (system != "cocoa" || backend != "metal") return 2;
#endif
  dock_test::Probe probe;
  probe.close_case = argc == 4;
  probe.system = system;
  probe.backend = backend == "dx12" ? RendererBackend::dx12 :
                  backend == "vulkan" ? RendererBackend::vulkan : RendererBackend::metal;
  auto app = Application::create();
  if (!app) return 3;
  WindowOptions window;
  window.title("Dock / System probe");
  lab::dock::native_desktop().prepare(window, {{48, 60}, {800, 440}}, nullptr);
  AppRunnerOptions options;
  native_probe::configure_probe_loop(options);
  options.window = window.to_descriptor();
  native_probe::Frames state;
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    // Advance only on observed state. Never spin, drive the message loop
    // recursively or replace Workspace's close callback.
    const auto timer = cx.runtime.schedule_repeating_timer(10, [&](const ViewContext& tick) {
      if (state.finished_now([&] { return probe.tick(tick); })) native_probe::stop_platform_probe(tick.application);
    });
    if (!timer.value) app->platform_application().quit();
  };
  const int rc = app->run(*probe.root, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (rc || !state.passed()) {
    probe.diagnose();
    return 4;
  }
  std::cout << "dock.system ok system=" << probe.system << " backend=" << backend
            << " input=" << dock_test::input_name()
            << " cancel=escape,focus-loss restore=reused"
            << (probe.close_case ? " native-close=ok" : " redock=ok")
            << " undo=ok physical=unverified\n";
  return 0;
}

// Inject text and undo into a real Dock root while a host-side stream
// appends data. No files, services, audio device or PDF provider required.
#include "stream_probe.hpp"
#include "probe_loop.hpp"
#include "cgpui/prelude.hpp"

#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) try {
  using namespace cgpui;
  if (argc != 4) {
    std::cerr << "Usage: lab_studio_stream BACKEND SYSTEM control|history|full|compact\n";
    return 2;
  }
  const std::string_view backend = argv[1], system = argv[2], mode = argv[3];
  if (mode != "control" && mode != "history" && mode != "full" && mode != "compact") return 2;
  if (backend != "dx12" && backend != "vulkan" && backend != "metal") return 2;
  if (system != "win32" && system != "x11" && system != "wayland" && system != "cocoa") return 2;
  studio_stream::Probe probe;
  probe.backend = backend;
  probe.system = system;
  probe.mode = mode;
  probe.panels.signal.chart.set_compact_uploads(mode == "compact");
  native_probe::Frames state;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Studio / Notes + Signal").size(1200, 690).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    probe.observer->set_ui_timing(true);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (state.finished_now([&] { return probe.step(frame); })) studio_probe::stop_loop(frame.application);
    });
    const auto timer = cx.runtime.schedule_timer(60'000, [&](const ViewContext& frame) {
      if (!state.finished_now([] { return native_probe::Result::failed; })) return;
      std::cerr << "studio.stream timeout\n";
      studio_probe::stop_loop(frame.application);
    });
    if (!timer.value) throw std::runtime_error("cannot arm studio.stream timeout");
  };
  studio_probe::configure_loop(options);
  const auto rc = app->run(*probe.root, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return !rc && state.passed() ? 0 : 4;
} catch (const std::exception& e) {
  std::cerr << "studio.stream: " << e.what() << '\n';
  return 4;
}

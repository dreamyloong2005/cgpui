// Opt-in, read-only sampling of the ordinary Dock workspace. No generated input.
#include "../../examples/dock/workspace.hpp"
#include "../support/native_probe_surface.hpp"
#include "../support/native_probe_loop.hpp"
#include "manual_log.hpp"
#include "manual_snapshot.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <chrono>
#include <iostream>
#include <optional>

namespace {
using namespace cgpui;
using namespace lab::dock;
using Clock = std::chrono::steady_clock;

bool supported(std::string_view backend, std::string_view system) {
  return (system == "win32" && (backend == "dx12" || backend == "vulkan")) ||
         ((system == "x11" || system == "wayland") && backend == "vulkan") ||
         (system == "cocoa" && backend == "metal");
}

struct Session {
  Workspace workspace;
  std::unique_ptr<FrameObserver> observer;
  std::optional<dock_test::ManualLog> log;
  RendererBackendInfo device;
  Clock::time_point start = Clock::now();
  bool failed = false;
  bool finished = false;
  bool restoring = false;

  std::int64_t elapsed() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
  }

  void finish() {
    if (!finished && !failed) {
      finished = log && log->finish(elapsed());
      failed = !finished;
    }
  }

  bool sample(const ViewContext& cx, std::string_view backend, std::string_view system, bool check) {
    const auto root = cx.runtime.root_window_runtime_id();
    if (native_probe::system_of(cx, root) != system) return false;
    if (!log) {
      const auto frame = observer->latest(root);
      if (!frame) return elapsed() < 15000;
      if (frame->key.window != root || system_name(workspace.system) != system ||
          native_probe::backend_name(frame->backend.backend) != backend ||
          (restoring && !workspace.generation)) return false;
      device = frame->backend;
      if (!workspace.session.layout().valid() || !workspace.session.layout().group_of(3))
        return false;
    }
    for (const auto& [id, runtime] : workspace.windows) {
      const auto latest = observer->latest(runtime);
      // Resize invalidates latest(), even on the root. Record the gap
      // rather than ending an observation during a DPI transition.
      if (!latest && !log) return elapsed() < 15000;
      if (latest && (latest->key.window != runtime ||
                     !native_probe::same_device(device, latest->backend))) return false;
    }
    if (!log) {
      std::cerr << "Dock " << system << " / " << backend << " / " << device.adapter_name
                << " / physical=unverified\n";
      log.emplace(std::cout, native_probe::backend_name(device.backend),
                  system_name(workspace.system), device.software_adapter, check);
    }
    return log->sample(elapsed(), dock_test::manual_snapshot(workspace, *observer));
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 4 && argc != 6) {
    std::cerr << "Usage: lab_dock_manual BACKEND SYSTEM --check|--observe [--layout FILE]\n";
    return 2;
  }
  const std::string_view backend = argv[1], system = argv[2], mode = argv[3];
  const bool check = mode == "--check";
  if (!supported(backend, system) || (!check && mode != "--observe") ||
      (argc == 6 && (std::string_view(argv[4]) != "--layout" || !*argv[5]))) return 2;
  Session session;
  auto& workspace = session.workspace;
  if (argc == 6) {
    workspace.file = argv[5];
    std::error_code error;
    session.restoring = std::filesystem::exists(workspace.file, error);
    if (error || (check && !session.restoring)) return 3;
  }
  auto app = Application::create();
  if (!app) return 3;
  auto root = make_workspace(workspace);
  WindowOptions window;
  window.title(check ? "Dock / Preflight" : "Dock / Manual observation").size(1152, 660);
  workspace.prepare(window);
  if (!workspace.status.empty()) {
    std::cerr << workspace.status << '\n';
    return 3;
  }
  AppRunnerOptions options;
  if (check) native_probe::configure_probe_loop(options);
  options.window = window.to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    workspace.attach(cx);
    session.observer = std::make_unique<FrameObserver>(cx.runtime);
    // Cocoa may terminate inside quit(). Only an explicit preflight
    // completion or normal root close can seal a trace.
    cx.runtime.set_close_requested_callback([&](const ViewContext& root) {
      if (check || session.failed || session.finished) return;
      if (!session.log || !session.sample(root, backend, system, false)) session.failed = true;
      session.finish();
    });
    const auto timer = cx.runtime.schedule_repeating_timer(100, [&](const ViewContext& tick) {
      // Do not replace the workspace's close callback or request redraws.
      if (session.failed || session.finished) return;
      session.failed = !session.sample(tick, backend, system, check);
      if (check && session.log) session.finish();
      if (session.failed || session.finished) native_probe::stop_platform_probe(tick.application);
    });
    if (!timer.value) app->platform_application().quit();
  };
  const auto rc = app->run(*root, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (rc || session.failed || !session.finished) {
    std::cerr << "Dock observation incomplete; check window system, renderer and output\n";
    return 4;
  }
  return 0;
}

#include "../../examples/inspection/host.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/prelude.hpp"

#include <chrono>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using Status = devtools::InspectionStatus;
using Clock = std::chrono::steady_clock;

struct Probe {
  inspection::Host host;
  std::string_view mode;
  int step = 0;
  std::uint64_t first = 0;
  Clock::time_point requested;
  TimerId poll;
  bool verified = false;
  int idle_before_target = 0;

  void tick(const ViewContext& cx) {
    if (verified) return;
    Window target(cx.runtime, cx.runtime.root_window_runtime_id()), tool(cx.runtime, host.tool());
    if (!target.active() || !tool.active()) return cx.application.quit();
    auto key = [&](std::uint32_t code, bool repeat = false) {
      tool.with_context([&](const ViewContext& view) {
        view.test_context().dispatch_keystroke(KeyboardKey{.key_code = code, .repeated = repeat});
      });
    };
    auto status = host.presented();
    if (step == 0) {
      if (status != Status::idle) return;
      if (!host.target_ready()) {
        ++idle_before_target;
        return;
      }
      if (host.read()) return cx.application.quit();
      key(13);
      requested = Clock::now();
      key(mode == "statistics" ? 'S' : 'T');
      ++step;
      return;
    }
    if (step == 1) {
      if (status != Status::pending) return;
      if (host.read()) return cx.application.quit();
      key(13, true);
      if (host.read()) return cx.application.quit();
      key(mode == "deny" ? 27 : 13);
      step = mode == "deny" ? 4 : 2;
      return;
    }
    if (step == 2 || step == 3) {
      if (status != Status::active) return;
      const auto snapshot = host.read();
      if (!snapshot || !snapshot->paint_commands || !snapshot->submitted_commands) return cx.application.quit();
      const auto& nodes = snapshot->nodes;
      if (mode == "statistics" ? !nodes.empty() :
          nodes.size() != 3 || nodes[2].parent != 0 || nodes[2].role != AccessibilityRole::slider)
        return cx.application.quit();
      if (step == 2) {
        first = snapshot->frame;
        target.request_render();
        ++step;
        return;
      }
      if (snapshot->frame <= first) return;
      ++step;
      if (mode != "expire") key(27);
      else {
        // Do not keep the application awake while its own expiry timer is pending.
        if (!cx.runtime.cancel_timer(poll)) return cx.application.quit();
        (void)cx.runtime.schedule_timer(30500, [this](const ViewContext& wake) { tick(wake); });
      }
      return;
    }
    const auto terminal = mode == "deny" ? Status::denied :
                          mode == "expire" ? Status::expired : Status::revoked;
    if (status != terminal) return;
    if (mode == "expire" && Clock::now() - requested < std::chrono::seconds(30)) return cx.application.quit();
    key('T');
    key(13);
    if (host.read() || host.presented() != terminal) return cx.application.quit();
    const auto info = target.backend_info(), second = tool.backend_info();
    if (info.backend == RendererBackend::unknown || info.backend != second.backend ||
        info.adapter_name.empty() || info.adapter_name != second.adapter_name ||
        info.software_adapter != second.software_adapter ||
        !info.fallback_reason.empty() || !second.fallback_reason.empty()) return cx.application.quit();
    const auto backend = info.backend == RendererBackend::vulkan ? "vulkan" :
                         info.backend == RendererBackend::dx12 ? "dx12" : "metal";
    const auto native = cx.platform_window.native_surface();
    const auto system = std::holds_alternative<Win32SurfaceHandle>(native) ? "win32" :
                        std::holds_alternative<WaylandSurfaceHandle>(native) ? "wayland" :
                        std::holds_alternative<X11SurfaceHandle>(native) ? "x11" :
                        std::holds_alternative<MetalSurfaceHandle>(native) ? "cocoa" : "other";
    std::cout << "mode=" << mode << " system=" << system << " backend=" << backend << " adapter="
              << info.adapter_name << " software=" << info.software_adapter
              << " input=injected physical=unverified terminal=checked early_ticks=" << idle_before_target << " elapsed_ms="
              << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - requested).count() << '\n';
    verified = true;
    cx.application.quit();
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  Probe probe;
  probe.mode = argv[1];
  if (probe.mode != "statistics" && probe.mode != "tree" && probe.mode != "deny" && probe.mode != "expire") return 2;
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Progress A").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.host.attach(cx);
    probe.poll = cx.runtime.schedule_repeating_timer(30, [&](const ViewContext& tick) { probe.tick(tick); });
    (void)cx.runtime.schedule_timer(probe.mode == "expire" ? 40000 : 10000,
                                    [](const ViewContext& tick) { tick.application.quit(); });
  };
  const int result = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  if (result || !probe.verified)
    std::cerr << "inspection failed: mode=" << probe.mode << " result=" << result << " step=" << probe.step
              << " presented=" << static_cast<int>(probe.host.presented()) << '\n';
  return result || !probe.verified ? 1 : 0;
}

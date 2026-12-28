// Opt-in M1 native probe. The application keeps both of its existing callbacks.
#include "cgpui/prelude.hpp"
#include "cgpui/testing/locator.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_loop.hpp"
#include "../support/native_probe_surface.hpp"

#include <iostream>
#include <memory>
#include <string_view>

int main(int argc, char** argv) {
  using namespace cgpui;
  using namespace cgpui::testing;
  if (argc != 2) return 2;
  const std::string_view requested = argv[1];
  const auto backend = requested == "dx12" ? RendererBackend::dx12 :
      requested == "vulkan" ? RendererBackend::vulkan :
      requested == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (backend == RendererBackend::unknown) return 2;
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  std::unique_ptr<FrameObserver> observer;
  std::optional<NodeHandle> previous;
  native_probe::Frames progress;
  RendererBackendInfo device;
  std::string_view system;
  int renders = 0;
  int frames = 0;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI - Observation").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_render_callback([&](const ViewContext&, const RenderRecord&) { ++renders; });
    auto inspect = [&](const ViewContext& context) {
      using Verdict = native_probe::Result;
      const auto frame = observer->latest(context.window_runtime_id);
      if (!frame) return Verdict::failed;
      if (!frames) {
        device = frame->backend;
        system = native_probe::system_of(context, context.window_runtime_id);
      }
      const Locator slider{.key_path = {"demo/slider"}, .role = AccessibilityRole::slider};
      const auto handle = locate(*frame, slider).unique();
      const auto node = handle ? observer->resolve(*handle) : nullptr;
      if (!node || !node->bounds || frame->backend.backend != backend ||
          system.empty() || system != native_probe::system_of(context, context.window_runtime_id) ||
          !native_probe::same_device(device, frame->backend) ||
          frame->key.present_sequence != frames + 1 || frame->statistics.present_count != 1 ||
          node->value != (frames ? "75%" : "25%") || (previous && observer->resolve(*previous)))
        return Verdict::failed;
      previous = handle;
      std::cout << requested << " seq=" << frame->key.present_sequence
                << " nodes=" << frame->nodes.size() << " slider=" << node->value
                << " system=" << system << " software=" << device.software_adapter << " " << device.adapter_name << '\n';
      if (++frames == 2) return Verdict::passed;
      scene.set_percent(75);
      context.request_render();
      return Verdict::pending;
    };
    cx.runtime.set_after_frame_callback([&, inspect](const ViewContext& context) {
      if (progress.finished_now([&] { return inspect(context); })) native_probe::stop_platform_probe(context.application);
    });
  };
  native_probe::configure_probe_loop(options);
  const int status = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return !status && progress.passed() && frames == 2 && renders >= frames && !observer->resolve(*previous) ? 0 : 4;
}

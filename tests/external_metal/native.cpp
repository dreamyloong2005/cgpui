#include "probe.hpp"
#include "probe_completion.hpp"
#include "../support/frame_pool.hpp"
#include "../support/native_probe_loop.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"

#include <iostream>
#include <string_view>
#include <unistd.h>

namespace {
using namespace cgpui;

bool ready(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return result && *result;
}

struct Owner {
  std::unique_ptr<PlatformWindow> window;
  std::unique_ptr<Renderer> renderer;

  bool open(PlatformApplication& app, bool report) {
    auto surface = app.create_window({.title = "scene3d.external", .size = {440,300}}, [](const PlatformEvent&) {});
    if (!ready(surface)) return false;
    window = std::move(*surface);
    const auto handle = window->native_surface();
    const auto system = native_probe::system_of(handle);
    if (system != "cocoa") return false;
    auto device = create_renderer({.native_surface = handle,
        .framebuffer_size = window->state().framebuffer_size, .scale = {1}});
    if (!ready(device)) return false;
    renderer = std::move(*device);
    const auto info = renderer->backend_info();
    if (report)
      std::cout << "surface=" << system << " requested=metal actual=" << native_probe::backend_name(info.backend)
                << " adapter=" << info.adapter_name << " generation=" << info.device_generation
                << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
    return info.backend == RendererBackend::metal && !info.adapter_name.empty() && info.device_generation == 1 &&
           !info.software_adapter && info.fallback_reason.empty();
  }
};

int run(bool queue) {
  using namespace lab::external;
  using namespace lab::external::metal;
  auto app = create_platform_application();
  if (!ready(app)) return 4;
  native_probe::guard_probe_exit();
  const auto counts = std::make_shared<Counts>();
  CompletionAudit audit(queue);
  NativePass::Handle last;
  {
    Owner first, second;
    if (!first.open(**app, true)) return 5;
    Probe probe{{*first.renderer}};
    if (queue) {
      if (!independent_queue(probe, counts, last)) return 6;
    } else {
      if (!second.open(**app, false) ||
          !native_probe::same_device(first.renderer->backend_info(), second.renderer->backend_info())) return 7;
      if (!publications(probe, *second.renderer, counts, last)) return 8;
    }
    if (!last || last->expired()) return 9;
  }
  if (!last->expired() || !drained(*counts)) return 10;
  std::cout << (queue ? "external.queue" : "external.retirement")
            << " created=" << counts->created << " retired=" << counts->retired
            << " recorded=" << counts->recorded << " errors=" << counts->errors << '\n';
  if (counts->created != (queue ? 1u : 23u) || counts->recorded != (queue ? 1u : 18u)) return 11;
  if (!audit.completed()) return 12;
  std::cout << (queue ? "scene3d.external: independent queue passed\n" :
                        "scene3d.external: Dock, publication, rejection and retirement passed\n");
  return 0;
}
} // namespace

int main(int argc, char** argv) {
  const bool queue = argc == 3 && std::string_view(argv[2]) == "--queue";
  if ((argc != 2 && !queue) || std::string_view(argv[1]) != "metal") {
    std::cerr << "Expected lab_metal_external_probe metal [--queue]\n";
    return 2;
  }
  if (!cgpui::NativePass::support(cgpui::RendererBackend::metal)) return 3;
  // Direct mcpp smoke runs have no Python timeout. A wait on the first,
  // unpublished image would block even before the producer watchdog starts.
  ::alarm(55);
  return cgpui_test::with_frame_pool([&] { return run(queue); });
}

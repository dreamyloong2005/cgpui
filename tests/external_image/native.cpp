#include "probe.hpp"
#include "queue_probe.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"

#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;

struct ProbeWindow {
  std::unique_ptr<PlatformWindow> surface;
  std::unique_ptr<Renderer> renderer;

  bool open(PlatformApplication& app, RendererBackend expected, bool software, bool report) {
    auto window = app.create_window({.title = "scene3d.external", .size = {440,300}}, [](const PlatformEvent&) {});
    if (!window) {
      std::cerr << window.error().message << '\n';
      return false;
    }
    surface = std::move(*window);
    auto created = create_renderer({.native_surface = surface->native_surface(),
        .framebuffer_size = surface->state().framebuffer_size, .scale = {1}});
    if (!created) {
      std::cerr << created.error().message << '\n';
      return false;
    }
    renderer = std::move(*created);
    const auto info = renderer->backend_info();
    const auto system = native_probe::system_of(surface->native_surface());
    if (report)
      std::cout << "surface=" << system << " requested=" << native_probe::backend_name(expected)
                << " actual=" << int(info.backend) << " adapter=" << info.adapter_name
                << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
    return info.backend == expected && !system.empty() && !info.adapter_name.empty() &&
           info.fallback_reason.empty() && (!info.software_adapter || software);
  }
};
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  using namespace lab::external;
  const bool software = argc == 3 && std::string_view(argv[2]) == "--allow-software";
  const bool recovery = argc == 3 && std::string_view(argv[2]) == "--recovery";
  const bool queue = argc == 3 && std::string_view(argv[2]) == "--queue";
  const std::string_view name = argc == 2 || software || recovery || queue ? argv[1] : "";
  const auto expected = name == "dx12" ? RendererBackend::dx12 :
                        name == "vulkan" ? RendererBackend::vulkan : RendererBackend::unknown;
  if (!NativePass::support(expected)) {
    std::cerr << "Expected lab_external_image dx12|vulkan [--allow-software|--recovery|--queue]\n";
    return 2;
  }
  if (queue) return queue_probe(expected) ? 0 : 8;
#ifdef _WIN32
  if (recovery) return recover(expected) ? 0 : 3;
#else
  if (recovery) return 3;
#endif
  auto app = create_platform_application();
  if (!app) return 4;
  auto counts = std::make_shared<Counts>();
  {
    ProbeWindow a, b;
    if (!a.open(**app, expected, software, true) || !b.open(**app, expected, software, false) ||
        !native_probe::same_device(a.renderer->backend_info(), b.renderer->backend_info())) return 5;
    Scenario scene{*a.renderer};
    if (!exercise(scene, *b.renderer, counts)) return 6;
  }
  std::cout << "external.retirement created=" << counts->created << " retired=" << counts->retired
            << " recorded=" << counts->recorded << " errors=" << counts->errors << '\n';
  if (counts->errors || counts->retired != 22 || counts->created != counts->retired) return 7;
  std::cout << "scene3d.external: Dock, publication, rejection and retirement passed\n";
}

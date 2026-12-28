#include "pressure.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/vulkan_producer.hpp"

#include <iostream>

int main(int argc, char** argv) {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  using namespace cgpui;
  using namespace lab::external;
  const bool retention = argc >= 4 && std::string_view(argv[argc - 1]) == "--retention";
  if (retention) --argc;
  const bool software = argc == 4 && std::string_view(argv[3]) == "--allow-software";
  if (argc != 3 && !software) return 2;
  const std::string_view backend = argv[1], mode = argv[2];
  const bool vulkan = backend == "vulkan";
  const auto policy = mode == "queue" ? PressureMode::queue :
                      mode == "reuse" ? PressureMode::reuse : PressureMode::inline_record;
  const bool queue = policy != PressureMode::inline_record;
  if ((!queue && mode != "inline") || (!vulkan && backend != "dx12") ||
      (vulkan && policy == PressureMode::reuse) || (software && (queue || !vulkan))) return 2;
  auto app = create_platform_application();
  if (!app) return 3;
  auto window = (*app)->create_window({.title = "scene3d.external.pressure", .size = {440,300}},
                                     [](const PlatformEvent&) {});
  if (!window) return 4;
  RenderSurfaceDescriptor desc{.native_surface = (*window)->native_surface(),
      .framebuffer_size = (*window)->state().framebuffer_size, .scale = {1}};
  auto renderer = queue && vulkan ? create_vulkan_renderer_with_producer(desc) : create_renderer(desc);
  if (!renderer) {
    std::cerr << renderer.error().message << '\n';
    return 5;
  }
  const auto info = (*renderer)->backend_info();
  const auto surface = native_probe::system_of(desc.native_surface);
  if (surface.empty() || native_probe::backend_name(info.backend) != backend || info.adapter_name.empty() ||
      !info.fallback_reason.empty() || (info.software_adapter && !software) || info.device_generation != 1)
    return 6;
  std::cout << "pressure.begin surface=" << surface << " backend=" << backend << " mode=" << mode
            << " software=" << info.software_adapter << " width=" << desc.framebuffer_size.width
            << " height=" << desc.framebuffer_size.height << " generation=" << info.device_generation
            << " adapter=" << info.adapter_name << std::endl;
  if (retention) return retention_run(*renderer, policy, info) ? 0 : 9;
  if (!pressure_run(**renderer, policy, info)) return 7;
  renderer->reset();
  return pressure_memory("closed", 300, info) ? 0 : 8;
#else
  return 2;
#endif
}

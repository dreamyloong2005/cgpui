#include "queue_probe.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/renderer/vulkan_producer.hpp"

#include <iostream>
#include <optional>

namespace lab::external {

bool queue_probe(cgpui::RendererBackend backend) {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  using namespace cgpui;
  auto app = create_platform_application();
  if (!app) return false;
  auto window = (*app)->create_window({.title = "scene3d.external.queue", .size = {440,300}},
                                      [](const PlatformEvent&) {});
  if (!window) return false;
  RenderSurfaceDescriptor desc{.native_surface = (*window)->native_surface(),
      .framebuffer_size = (*window)->state().framebuffer_size, .scale = {1}};
  const bool vulkan = backend == RendererBackend::vulkan;
#ifdef _WIN32
  std::optional<QueueVulkanHooks> hooks;
  if (vulkan && !hooks.emplace().installed) return false;
#endif
  auto renderer = vulkan ? create_vulkan_renderer_with_producer(desc) : create_renderer(desc);
  if (!renderer) {
    std::cerr << renderer.error().message << '\n';
    return false;
  }
  const auto info = (*renderer)->backend_info();
  const auto system = native_probe::system_of(desc.native_surface);
  std::cout << "surface=" << system << " requested=" << native_probe::backend_name(backend)
            << " actual=" << int(info.backend) << " adapter=" << info.adapter_name
            << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
  if (system.empty() || info.backend != backend || info.adapter_name.empty() ||
      info.software_adapter || !info.fallback_reason.empty()) return false;
  Scenario scene{**renderer};
#ifdef _WIN32
  // The recreated Vulkan device must supply a fresh queue and dispatch.
  if (vulkan && !queue_cycle(scene, desc.framebuffer_size, true)) return false;
#endif
  if (!queue_cycle(scene, desc.framebuffer_size, false)) return false;
#ifdef _WIN32
  if (!vulkan && !queue_dx12_recovery(**renderer)) return false;
#endif
  renderer->reset();
  std::cout << "scene3d.external: independent queue passed\n";
  return true;
#else
  return false;
#endif
}

} // namespace lab::external

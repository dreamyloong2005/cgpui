#include "offscreen_probe_window.hpp"
#include "frame_pool.hpp"
#include "native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"
#if defined(__APPLE__)
#include "native_probe_loop.hpp"
#endif

#include <iostream>

namespace native_probe {
namespace {
bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return result && *result;
}
} // namespace

int run_offscreen_probe(const ProbeOptions& options, const char* title,
                        const std::function<bool(cgpui::Renderer&, cgpui::Size)>& sequence) {
  using namespace cgpui;
  const auto expected = options.backend;
  return cgpui_test::with_frame_pool([&] {
    auto app = create_platform_application();
    if (!ok(app)) return 6;
#if defined(__APPLE__)
    guard_probe_exit();
#endif
    auto window = (*app)->create_window({.title = title, .size = {320,200}}, [](const PlatformEvent&) {});
    if (!ok(window)) return 7;
    const auto size = (*window)->state().framebuffer_size;
    const auto handle = (*window)->native_surface();
    const auto surface = system_of(handle);
    if (surface.empty() || (surface == "cocoa") != (expected == RendererBackend::metal) ||
        (expected == RendererBackend::dx12 && surface != "win32")) return 7;
    auto renderer = create_renderer({.native_surface = handle, .framebuffer_size = size, .scale = {1}});
    if (!ok(renderer)) return 8;
    const auto info = (*renderer)->backend_info();
    std::cout << "surface=" << surface << " requested=" << backend_name(expected)
              << " actual=" << backend_name(info.backend)
              << " adapter=" << info.adapter_name << " generation=" << info.device_generation
              << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
    if (info.backend != expected || info.adapter_name.empty() || !info.device_generation ||
        !info.fallback_reason.empty() || (info.software_adapter && !options.software)) return 9;
    if (!sequence(**renderer, size) || !same_device(info, (*renderer)->backend_info())) return 10;
    return 0;
  });
}

} // namespace native_probe

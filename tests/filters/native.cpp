// Explicit opt-in renderer readback, not a physical-display or input claim.
#include "../support/frame_pool.hpp"
#include "retirement.hpp"
#include "sequence.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/renderer/image_filter.hpp"

#if defined(_WIN32)
#include "../support/win32_desktop_test_support.hpp"
#elif defined(__APPLE__)
#include "../support/native_probe_loop.hpp"
#endif

#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
  using namespace cgpui;
  const bool software = argc == 3 && std::string_view(argv[2]) == "--allow-software";
  const std::string_view name = argc == 2 || software ? argv[1] : "";
  const auto expected = name == "dx12" ? RendererBackend::dx12 :
                        name == "vulkan" ? RendererBackend::vulkan :
                        name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (expected == RendererBackend::unknown || (expected == RendererBackend::metal && software)) {
    std::cerr << "Expected lab_filter_probe dx12|vulkan [--allow-software] or lab_filter_probe metal\n";
    return 2;
  }
  const auto ok = [](const auto& result) {
    if (!result) std::cerr << result.error().message << '\n';
    return bool(result);
  };
  if (!ok(ImageFilter::support(expected))) return 3;
#if defined(_WIN32)
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
#endif
  lab::filters::Retirement audit;
  const int status = cgpui_test::with_frame_pool([&] {
    auto app = create_platform_application();
    if (!ok(app) || !*app) return 4;
#if defined(__APPLE__)
    native_probe::guard_probe_exit();
#endif
    auto window = (*app)->create_window({.title = "S2 filter", .size = {320, 200}}, [](const PlatformEvent&) {});
    if (!ok(window) || !*window) return 5;
    const auto size = (*window)->state().framebuffer_size;
    const auto handle = (*window)->native_surface();
    const auto surface = native_probe::system_of(handle);
    if (surface.empty() || (surface == "cocoa") != (expected == RendererBackend::metal) ||
        (expected == RendererBackend::dx12 && surface != "win32")) return 5;
    auto renderer = create_renderer({.native_surface = handle, .framebuffer_size = size, .scale = {1}});
    if (!ok(renderer) || !*renderer) return 6;
    const auto info = (*renderer)->backend_info();
    std::cout << "surface=" << surface << " requested=" << name << " actual=" << native_probe::backend_name(info.backend)
              << " adapter=" << info.adapter_name << " generation=" << info.device_generation
              << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
    if (info.backend != expected || info.adapter_name.empty() || !info.fallback_reason.empty() ||
        (info.software_adapter && !software)) return 7;
    if (!lab::filters::sequence(**renderer, size, audit) ||
        !native_probe::same_device(info, (*renderer)->backend_info())) return 8;
    return 0;
  });
  if (status) return status;
  if (!audit.drained("closed")) return 9;
  std::cout << "S2 filter: CPU reference, alpha, edges, nearest/linear, UI clip, scale, IDs, budgets, retirement passed\n";
  return 0;
}

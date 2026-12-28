#include "probe_window.hpp"
#include "../support/native_probe_surface.hpp"

#include <iostream>

namespace lab::native {
namespace {
bool ready(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return result && *result;
}
} // namespace

bool Owner::open(cgpui::PlatformApplication& app, cgpui::RendererBackend backend, bool software, bool report) {
  using namespace cgpui;
  auto created = app.create_window({.title = "S6 native", .size = {320,200}}, [](const PlatformEvent&) {});
  if (!ready(created)) return false;
  window = std::move(*created);
  const auto handle = window->native_surface();
  const auto surface = native_probe::system_of(handle);
  if (surface.empty() || (surface == "cocoa") != (backend == RendererBackend::metal) ||
      (backend == RendererBackend::dx12 && surface != "win32")) return false;
  auto device = create_renderer({.native_surface = handle,
      .framebuffer_size = window->state().framebuffer_size, .scale = {1}});
  if (!ready(device)) return false;
  renderer = std::move(*device);
  const auto info = renderer->backend_info();
  if (report)
    std::cout << "surface=" << surface << " requested=" << native_probe::backend_name(backend)
              << " actual=" << native_probe::backend_name(info.backend)
              << " adapter=" << info.adapter_name << " generation=" << info.device_generation
              << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
  return info.backend == backend && !info.adapter_name.empty() && info.device_generation == 1 &&
         info.fallback_reason.empty() && (!info.software_adapter || software);
}

bool Owner::same_adapter(const Owner& other) const {
  return native_probe::system_of(window->native_surface()) == native_probe::system_of(other.window->native_surface()) &&
         native_probe::same_device(renderer->backend_info(), other.renderer->backend_info());
}

} // namespace lab::native

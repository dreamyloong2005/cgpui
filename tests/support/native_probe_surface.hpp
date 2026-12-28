#pragma once

#include "cgpui/prelude.hpp"

#include <string_view>

namespace native_probe {

inline std::string_view backend_name(cgpui::RendererBackend backend) {
  using cgpui::RendererBackend;
  if (backend == RendererBackend::dx12) return "dx12";
  if (backend == RendererBackend::vulkan) return "vulkan";
  if (backend == RendererBackend::metal) return "metal";
  return {};
}

inline std::string_view system_of(const cgpui::NativeSurfaceHandle& handle) {
  using namespace cgpui;
  if (const auto* x = std::get_if<X11SurfaceHandle>(&handle); x && x->display && x->window) return "x11";
  if (const auto* w = std::get_if<WaylandSurfaceHandle>(&handle); w && w->display && w->surface) return "wayland";
  if (const auto* win = std::get_if<Win32SurfaceHandle>(&handle); win && win->hwnd) return "win32";
  if (const auto* mac = std::get_if<MetalSurfaceHandle>(&handle); mac && mac->layer) return "cocoa";
  return {};
}

inline std::string_view system_of(const cgpui::ViewContext& cx, cgpui::WindowRuntimeId id) {
  const auto* record = cx.runtime.window_runtime_record(id);
  if (!record || !record->window) return {};
  return system_of(record->window->native_surface());
}

inline bool same_device(const cgpui::RendererBackendInfo& a, const cgpui::RendererBackendInfo& b) {
  return a.backend == b.backend && !a.adapter_name.empty() && a.adapter_name == b.adapter_name &&
         a.vendor_id == b.vendor_id && a.adapter_luid == b.adapter_luid &&
         a.software_adapter == b.software_adapter && a.fallback_reason.empty() && b.fallback_reason.empty();
}

} // namespace native_probe

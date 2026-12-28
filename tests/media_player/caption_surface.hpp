#pragma once

#include "../support/native_probe_surface.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>
#include <memory>
#include <optional>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace lab::media::probe {

class CaptionSurface {
 public:
  static bool accepts(std::string_view backend) {
#if defined(__APPLE__) && TARGET_OS_OSX
    return backend == "metal";
#elif defined(_WIN32)
    return backend == "dx12" || backend == "vulkan";
#elif defined(__linux__) && !defined(__ANDROID__)
    return backend == "vulkan";
#else
    return false;
#endif
  }

  bool observe(const cgpui::ViewContext& cx, const cgpui::FrameSample& frame, std::string_view requested) {
    const auto& info = frame.backend;
    const auto name = native_probe::backend_name(info.backend);
    const auto surface = cx.platform_window.native_surface();
    const auto system = native_probe::system_of(surface);
    if (name.empty() || name != requested || !info.fallback_reason.empty() || system.empty()) return false;
    if (!device_) {
      std::cout << "backend=" << name << " system=" << system << " adapter=" << info.adapter_name
                << " software=" << info.software_adapter << " scale=" << frame.scale.value << '\n';
      device_ = info;
    }
#if defined(__APPLE__) && TARGET_OS_OSX
    return system == "cocoa" && name == "metal" && !info.software_adapter &&
           native_probe::same_device(*device_, info) && observe_window(std::get<cgpui::MetalSurfaceHandle>(surface));
#else
    return true;
#endif
  }

#if defined(__APPLE__) && TARGET_OS_OSX
  [[nodiscard]] bool request(bool fullscreen);
  [[nodiscard]] bool settled(bool fullscreen) const;
#else
  [[nodiscard]] bool request(bool) { return true; }
  [[nodiscard]] bool settled(bool) const { return true; }
#endif

 private:
  std::optional<cgpui::RendererBackendInfo> device_;
#if defined(__APPLE__) && TARGET_OS_OSX
  struct Window;
  std::shared_ptr<Window> window_;
  bool observe_window(cgpui::MetalSurfaceHandle surface);
#endif
};

} // namespace lab::media::probe

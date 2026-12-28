#pragma once

#include "cgpui/platform/platform_application.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

#include <memory>

namespace lab::native {

// Keep the surface alive when deliberately destroying just the renderer.
struct Owner {
  std::unique_ptr<cgpui::PlatformWindow> window;
  std::unique_ptr<cgpui::Renderer> renderer;

  bool open(cgpui::PlatformApplication& app, cgpui::RendererBackend backend, bool software, bool report);
  bool same_adapter(const Owner& other) const;
};

} // namespace lab::native

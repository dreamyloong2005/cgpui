#pragma once

#include "cgpui/renderer/renderer_backend_info.hpp"

#include <optional>

namespace shader_probe {

enum class ShaderHost { windows, linux_desktop, macos, unsupported };
enum class ShaderMode { trace, measure, reject_target };

struct ShaderArguments {
  cgpui::RendererBackend backend;
  const char* path; // Borrows argv for the lifetime of the probe.
  ShaderMode mode;
};

[[nodiscard]] ShaderHost shader_host();
[[nodiscard]] std::optional<ShaderArguments> shader_arguments(int argc, const char* const* argv,
                                                              ShaderHost host = shader_host());

} // namespace shader_probe

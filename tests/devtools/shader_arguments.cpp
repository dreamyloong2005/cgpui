#include "shader_arguments.hpp"

#include <string_view>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace shader_probe {

ShaderHost shader_host() {
#if defined(_WIN32)
  return ShaderHost::windows;
#elif defined(__linux__) && !defined(__ANDROID__)
  return ShaderHost::linux_desktop;
#elif defined(__APPLE__) && TARGET_OS_OSX
  return ShaderHost::macos;
#else
  return ShaderHost::unsupported;
#endif
}

std::optional<ShaderArguments> shader_arguments(int argc, const char* const* argv, ShaderHost host) {
  using cgpui::RendererBackend;
  if (!argv || (argc != 4 && argc != 5)) return std::nullopt;
  for (int i = 1; i < argc; ++i) if (!argv[i] || !*argv[i]) return std::nullopt;
  if (std::string_view(argv[2]) != "--watch-effect" || std::string_view(argv[3]).starts_with("--"))
    return std::nullopt;

  const std::string_view name = argv[1];
  RendererBackend backend;
  if (name == "dx12" && host == ShaderHost::windows) backend = RendererBackend::dx12;
  else if (name == "vulkan" && (host == ShaderHost::windows || host == ShaderHost::linux_desktop))
    backend = RendererBackend::vulkan;
  else if (name == "metal" && host == ShaderHost::macos) backend = RendererBackend::metal;
  else return std::nullopt;

  ShaderMode mode = ShaderMode::trace;
  if (argc == 5) {
    const std::string_view option = argv[4];
    if (option == "--measure") mode = ShaderMode::measure;
    else if (option == "--reject-target") mode = ShaderMode::reject_target;
    else return std::nullopt;
  }
  return ShaderArguments{backend, argv[3], mode};
}

} // namespace shader_probe

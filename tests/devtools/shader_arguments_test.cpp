// Pure CLI contracts: no filesystem access, native windows or GPU required.
#include "shader_arguments.hpp"

#include <string_view>

namespace {
using cgpui::RendererBackend;
using namespace shader_probe;

bool host_modes() {
  struct Case { ShaderHost host; const char* name; RendererBackend backend; };
  constexpr Case cases[]{
      {ShaderHost::windows, "dx12", RendererBackend::dx12},
      {ShaderHost::windows, "vulkan", RendererBackend::vulkan},
      {ShaderHost::linux_desktop, "vulkan", RendererBackend::vulkan},
      {ShaderHost::macos, "metal", RendererBackend::metal}};
  constexpr auto path = "not published/progress.live.json";
  for (const auto& item : cases) {
    const auto matches = [&](const char* flag, ShaderMode expected) {
      const char* argv[]{"probe", item.name, "--watch-effect", path, flag};
      const auto args = shader_arguments(flag ? 5 : 4, argv, item.host);
      return args && args->backend == item.backend && args->mode == expected &&
             std::string_view(args->path) == path;
    };
    if (!matches(nullptr, ShaderMode::trace) || !matches("--measure", ShaderMode::measure) ||
        !matches("--reject-target", ShaderMode::reject_target)) return false;
  }
  return true;
}

bool invalid_arguments() {
  using enum ShaderHost;
  const char* argv[]{"probe", "dx12", "--watch-effect", "file.json", "--measure", "--reject-target"};
  if (shader_arguments(4, nullptr, windows) || shader_arguments(3, argv, windows) ||
      shader_arguments(6, argv, windows) || shader_arguments(4, argv, unsupported) ||
      shader_arguments(4, argv, linux_desktop) || shader_arguments(4, argv, macos)) return false;
  argv[1] = "vulkan";
  if (shader_arguments(5, argv, macos)) return false;
  argv[1] = "metal";
  if (shader_arguments(4, argv, windows) || shader_arguments(5, argv, linux_desktop)) return false;
  argv[1] = "auto";
  if (shader_arguments(4, argv, windows)) return false;
  argv[1] = "dx12";
  for (int i = 1; i < 5; ++i) {
    const auto saved = argv[i];
    argv[i] = nullptr;
    if (shader_arguments(5, argv, windows)) return false;
    argv[i] = "";
    if (shader_arguments(5, argv, windows)) return false;
    argv[i] = saved;
  }
  argv[4] = "--trace";
  if (shader_arguments(5, argv, windows)) return false;
  argv[3] = "--measure";
  if (shader_arguments(4, argv, windows)) return false;
  argv[3] = "file.json";
  argv[2] = "--watch";
  return !shader_arguments(4, argv, windows);
}
} // namespace

int main() { return host_modes() && invalid_arguments() ? 0 : 1; }

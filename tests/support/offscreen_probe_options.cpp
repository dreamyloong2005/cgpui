#include "offscreen_probe_options.hpp"

#include <string_view>

namespace native_probe {
using cgpui::RendererBackend;

std::optional<ProbeOptions> probe_options(std::span<const char* const> args, std::size_t program_count) {
  if (!program_count || args.size() <= program_count) return {};
  ProbeOptions options;
  const std::string_view backend = args[0];
  if (backend == "dx12") options.backend = RendererBackend::dx12;
  else if (backend == "vulkan") options.backend = RendererBackend::vulkan;
  else if (backend == "metal") options.backend = RendererBackend::metal;
  else return {};
  const auto path = [](std::string_view value) { return !value.empty() && !value.starts_with("--"); };
  for (auto program : args.subspan(1, program_count)) {
    if (!path(program)) return {};
    options.programs.push_back(program);
  }
  args = args.subspan(1 + program_count);
  if (!args.empty() && options.backend != RendererBackend::metal) {
    options.software = std::string_view(args[0]) == "--allow-software";
    options.recovery = std::string_view(args[0]) == "--recovery";
    if (options.software || options.recovery) args = args.subspan(1);
  }
  if (!args.empty()) {
    if (options.recovery || args.size() != 2 || std::string_view(args[0]) != "--wrong-target" ||
        !path(args[1])) return {};
    options.wrong_target = args[1];
  }
  if (options.backend == RendererBackend::metal && !options.wrong_target) return {};
  return options;
}

} // namespace native_probe

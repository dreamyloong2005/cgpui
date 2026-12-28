#include "probe_options.hpp"

#include <algorithm>
#include <string_view>

namespace lab::graph {
namespace {
using namespace cgpui;

bool available(const auto& program, RendererBackend backend) {
  if (backend == RendererBackend::dx12) return !program.dxil_vertex().empty() && !program.dxil_fragment().empty();
  if (backend == RendererBackend::vulkan) return !program.spirv_vertex().empty() && !program.spirv_fragment().empty();
  return backend == RendererBackend::metal && !program.metal_vertex().empty() && !program.metal_fragment().empty();
}

bool distinct(const MeshProgram& a, const MeshProgram& b, RendererBackend backend) {
  if (backend == RendererBackend::dx12) return !std::ranges::equal(a.dxil_fragment(), b.dxil_fragment());
  if (backend == RendererBackend::vulkan) return !std::ranges::equal(a.spirv_fragment(), b.spirv_fragment());
  return a.metal_fragment() != b.metal_fragment();
}
} // namespace

std::optional<GraphOptions> graph_options(std::span<const char* const> args) {
  if (args.size() < 5) return {};
  GraphOptions options;
  auto& probe = options.probe;
  const std::string_view name = args[0];
  if (name == "dx12") probe.backend = RendererBackend::dx12;
  else if (name == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (name == "metal") probe.backend = RendererBackend::metal;
  else return {};
  for (auto path : args.subspan(1, 4)) {
    if (!*path || std::string_view(path).starts_with("--")) return {};
    probe.programs.push_back(path);
  }
  args = args.subspan(5);
  if (!args.empty() && std::string_view(args.front()) == "--reject-target") {
    options.reject = true;
    args = args.subspan(1);
  }
  if (args.empty()) return options;
  if (args.size() != 1 || probe.backend == RendererBackend::metal) return {};
  if (std::string_view(args.front()) == "--allow-software") probe.software = true;
  else if (!options.reject && std::string_view(args.front()) == "--recovery") probe.recovery = true;
  else return {};
  return options;
}

ProgramSet classify(const Programs& programs, RendererBackend backend) {
  using enum ProgramSet;
  const auto& [bars, tint, copy, swap] = programs;
  if (!bars || bars->group_size() != 128 || !tint || tint->sampled() || !copy || !copy->sampled() ||
      !swap || !swap->sampled() || !available(*swap, backend)) return invalid;
  const bool missing_compute = !available(*bars, backend) ||
      (backend == RendererBackend::dx12 ? bars->dxil_compute().empty() :
       backend == RendererBackend::vulkan ? bars->spirv_compute().empty() : bars->metal_compute().empty());
  const bool missing_plain = !available(*tint, backend), missing_sampled = !available(*copy, backend);
  if (missing_compute + missing_plain + missing_sampled > 1 ||
      (!missing_sampled && !distinct(*copy, *swap, backend))) return invalid;
  if (missing_compute) return missing_bars;
  if (missing_plain) return missing_tint;
  return missing_sampled ? missing_copy : complete;
}

} // namespace lab::graph

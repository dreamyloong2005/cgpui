#include "probe_options.hpp"

namespace lab::compute {
namespace {
using namespace cgpui;

bool has_target(const ComputeProgram& program, RendererBackend backend) {
  if (backend == RendererBackend::dx12)
    return !program.dxil_compute().empty() && !program.dxil_vertex().empty() && !program.dxil_fragment().empty();
  if (backend == RendererBackend::vulkan)
    return !program.spirv_compute().empty() && !program.spirv_vertex().empty() && !program.spirv_fragment().empty();
  return backend == RendererBackend::metal && !program.metal_compute().empty() &&
         !program.metal_vertex().empty() && !program.metal_fragment().empty();
}
} // namespace

bool valid_programs(const native_probe::ProbeOptions& options, const Programs& programs,
                    const ComputeProgram::Handle& wrong) {
  constexpr unsigned groups[]{64,32,128};
  for (unsigned i = 0; i < programs.size(); ++i) {
    if (!programs[i] || programs[i]->group_size() != groups[i] ||
        !has_target(*programs[i], options.backend)) return false;
  }
  if (!options.wrong_target) return !wrong && options.backend != RendererBackend::metal;
  return wrong && !has_target(*wrong, options.backend);
}

} // namespace lab::compute

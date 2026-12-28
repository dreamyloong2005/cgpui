#include "probe_options.hpp"

namespace lab::meshes {
using cgpui::RendererBackend;

bool has_target(const cgpui::MeshProgram::Handle& program, RendererBackend backend) {
  if (!program || program->sampled()) return false;
  if (backend == RendererBackend::dx12) return !program->dxil_vertex().empty() && !program->dxil_fragment().empty();
  if (backend == RendererBackend::vulkan) return !program->spirv_vertex().empty() && !program->spirv_fragment().empty();
  return backend == RendererBackend::metal && !program->metal_vertex().empty() && !program->metal_fragment().empty();
}

} // namespace lab::meshes

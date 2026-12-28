#pragma once

#include "cgpui/renderer/compute_program.hpp"
#include "cgpui/renderer/mesh_program.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

namespace lab::graph {

// Windows standalone probe; no other live renderer may share the process.
bool recovery(cgpui::RendererBackend expected, const cgpui::ComputeProgram::Handle& bars,
              const cgpui::MeshProgram::Handle& copy, const cgpui::MeshProgram::Handle& swap);

} // namespace lab::graph

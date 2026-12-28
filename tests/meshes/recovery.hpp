#pragma once

#include "cgpui/renderer/mesh_program.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

namespace lab::meshes {

// Windows-only opt-in, in a standalone process with no other live renderer.
bool recovery(cgpui::RendererBackend expected, const cgpui::MeshProgram::Handle& tint);

} // namespace lab::meshes

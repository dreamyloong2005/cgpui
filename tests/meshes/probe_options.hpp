#pragma once

#include "cgpui/renderer/mesh_program.hpp"
#include "../support/offscreen_probe_options.hpp"

namespace lab::meshes {

bool has_target(const cgpui::MeshProgram::Handle& program, cgpui::RendererBackend backend);

} // namespace lab::meshes

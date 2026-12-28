#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

namespace lab::graph {

cgpui::MeshDescriptor quad(const cgpui::MeshProgram::Handle& program, unsigned width = 32, unsigned height = 32);

} // namespace lab::graph

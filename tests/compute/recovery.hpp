#pragma once

#include "cgpui/renderer/compute_program.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

namespace lab::compute {

// Windows-only opt-in; run in a separate process with no other live renderer.
bool recovery(cgpui::RendererBackend expected, const cgpui::ComputeProgram::Handle& count);

} // namespace lab::compute

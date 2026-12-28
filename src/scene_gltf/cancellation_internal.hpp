#pragma once

#include <stop_token>

namespace cgpui::scene3d::gltf {

// Unwind the current, private import only. No partially decoded mesh or
// texture escapes to the caller; the container translates the error.
void check_cancelled(const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

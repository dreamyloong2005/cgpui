#pragma once

#include "scene.hpp"

namespace lab::maps {
// Only the stand-alone map CLIs link this runner, not the shared scene.
int run(Scene& scene, const char* title);
} // namespace lab::maps

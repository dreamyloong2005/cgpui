#pragma once

#include "offscreen_probe_options.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

#include <functional>

namespace native_probe {

// The caller owns the desktop lease and attachment audit. Destruction and
// the outer autorelease pool must finish before it checks final retirement.
int run_offscreen_probe(const ProbeOptions& options, const char* title,
                        const std::function<bool(cgpui::Renderer&, cgpui::Size)>& sequence);

} // namespace native_probe

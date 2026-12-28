#pragma once

#include "cases.hpp"
#include "../support/offscreen_probe_options.hpp"

namespace lab::graph {

struct GraphOptions {
  native_probe::ProbeOptions probe;
  bool reject = false;
};

// A rejection run must have exactly one missing prerequisite. The final
// consumer is always swap, and must be valid on the requested backend.
enum class ProgramSet { invalid, complete, missing_tint, missing_bars, missing_copy };

std::optional<GraphOptions> graph_options(std::span<const char* const> args);
ProgramSet classify(const Programs& programs, cgpui::RendererBackend backend);

} // namespace lab::graph

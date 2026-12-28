#pragma once

#include "cgpui/renderer/renderer_backend_info.hpp"

#include <optional>
#include <span>
#include <vector>

namespace native_probe {

struct ProbeOptions {
  cgpui::RendererBackend backend = cgpui::RendererBackend::unknown;
  std::vector<const char*> programs;
  const char* wrong_target = nullptr;
  bool software = false;
  bool recovery = false;
};

// Each path borrows a string from argv; the span itself is not retained.
std::optional<ProbeOptions> probe_options(std::span<const char* const> args, std::size_t program_count);

} // namespace native_probe

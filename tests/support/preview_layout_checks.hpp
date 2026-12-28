#pragma once

#include "cgpui/ui/window_runtime.hpp"
#include "preview_occluder.hpp"

namespace layout_checks {
[[nodiscard]] bool before();
[[nodiscard]] bool after(const cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId b,
                         bool covered, bool upper, preview_layout::Occluder* mask = nullptr);
[[nodiscard]] bool save();
} // namespace layout_checks

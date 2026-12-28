#pragma once

#include "cgpui/ui/window_runtime.hpp"

namespace preview_layout {
class Occluder;
extern const char* failure;
[[nodiscard]] bool matches(unsigned& occluder_checks) noexcept;
[[nodiscard]] bool place(const cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId b,
                         bool covered, bool upper, Occluder* mask);
} // namespace preview_layout

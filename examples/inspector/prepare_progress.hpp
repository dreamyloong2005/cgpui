#pragma once

#include "cgpui/devtools/live_config.hpp"
#include "cgpui/renderer/effect_program.hpp"
#include <optional>

namespace cgpui { class WindowRuntime; }
namespace inspector {
[[nodiscard]] std::optional<cgpui::devtools::LiveError> prepare_progress(
    cgpui::WindowRuntime& runtime, const cgpui::EffectHandle& candidate);
} // namespace inspector

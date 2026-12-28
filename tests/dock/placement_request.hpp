#pragma once

#include "placement_sequence.hpp"

namespace cgpui { struct WindowRuntimeRecord; }

namespace dock_test {

// Opt-in only. A successful request is not evidence of the resulting state.
bool placement_supported(const cgpui::WindowRuntimeRecord& child);
std::optional<cgpui::PlatformWindowDisplayState> observed_placement_state(
    const cgpui::WindowRuntimeRecord& child);
bool request_placement_state(const cgpui::WindowRuntimeRecord& child,
                             cgpui::PlatformWindowDisplayState target);

#if defined(_WIN32)
inline constexpr bool supports_normal_position = true;
std::optional<NormalPosition> observed_normal_position(const cgpui::WindowRuntimeRecord& child,
    std::uintptr_t native_id, cgpui::PlatformWindowDisplayState target);
#else
inline constexpr bool supports_normal_position = false;
constexpr std::optional<NormalPosition> observed_normal_position(const cgpui::WindowRuntimeRecord&,
    std::uintptr_t, cgpui::PlatformWindowDisplayState) { return {}; }
#endif

} // namespace dock_test

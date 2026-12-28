#pragma once

#include "cgpui/dock/layout.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cgpui {

[[nodiscard]] std::string encode_dock_layout(const DockLayout& layout);
[[nodiscard]] std::optional<DockLayout> decode_dock_layout(std::string_view bytes);
// All arguments are logical coordinates, not framebuffer pixels.
[[nodiscard]] Rect fit_dock_window(Rect saved, std::span<const Rect> work_areas);

} // namespace cgpui

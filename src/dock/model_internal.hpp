#pragma once

#include "cgpui/dock/layout.hpp"

namespace cgpui::dock_detail {

inline constexpr std::size_t max_windows = 64;
inline constexpr std::size_t max_nodes = 2048;
inline constexpr std::size_t max_panels = 4096;
inline constexpr std::size_t max_depth = 64;

bool remove(DockLayout& layout, PanelId panel);
bool move(DockLayout& layout, PanelId panel, DockDrop target);
bool detach(DockLayout& layout, PanelId panel, Rect bounds, bool whole_group);

} // namespace cgpui::dock_detail

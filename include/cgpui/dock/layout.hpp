#pragma once

#include "cgpui/core/geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <variant>
#include <vector>

namespace cgpui {

using PanelId = std::uint64_t;
using DockNodeId = std::uint64_t;
using DockWindowId = std::uint64_t;
inline constexpr DockWindowId dock_main = 1;

struct DockTabs {
  std::vector<PanelId> panels;
  PanelId active = 0;
};

enum class DockAxis { horizontal, vertical };

struct DockSplit {
  DockAxis axis;
  float fraction;
  DockNodeId first;
  DockNodeId second;
};

using DockNode = std::variant<DockTabs, DockSplit>;

struct DockWindow {
  DockNodeId root = 1;
  DockNodeId focus = 1;
  bool maximized = false;
  Rect bounds{{80, 80}, {640, 420}}; // logical window placement
};

// A snapshot, not a live editor. Zero is reserved for "none". The only
// permitted empty group is the root of an otherwise empty main window.
struct DockLayout {
  std::map<DockNodeId, DockNode> nodes{{1, DockTabs{}}};
  std::map<DockWindowId, DockWindow> windows{{dock_main, DockWindow{}}};

  [[nodiscard]] const DockTabs* tabs(DockNodeId group) const;
  [[nodiscard]] DockNodeId group_of(PanelId panel) const;
  [[nodiscard]] DockWindowId window_of(DockNodeId node) const;
  [[nodiscard]] bool valid() const;
};

enum class DockEdge { center, left, right, top, bottom };

struct DockDrop {
  DockNodeId group = 0;
  DockEdge edge = DockEdge::center;
  // Index after removal. Omit for append.
  std::size_t index = std::numeric_limits<std::size_t>::max();
  bool outer = false;
};

} // namespace cgpui

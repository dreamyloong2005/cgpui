#include "host_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {

DockEdge edge_at(Rect area, Point p, float band) {
  const float left = p.x - area.origin.x;
  const float top = p.y - area.origin.y;
  const float right = area.size.width - left;
  const float bottom = area.size.height - top;
  const float nearest = std::min({left, top, right, bottom});
  if (nearest >= band) return DockEdge::center;
  if (nearest == left) return DockEdge::left;
  if (nearest == right) return DockEdge::right;
  return nearest == top ? DockEdge::top : DockEdge::bottom;
}

Rect highlight(Rect area, DockEdge edge, float share) {
  if (edge == DockEdge::left || edge == DockEdge::right) {
    if (edge == DockEdge::right) area.origin.x += area.size.width * (1 - share);
    area.size.width *= share;
  } else if (edge != DockEdge::center) {
    if (edge == DockEdge::bottom) area.origin.y += area.size.height * (1 - share);
    area.size.height *= share;
  }
  return area;
}

DockPreview insertion(DockWindowId window, DockNodeId group, const TabStrip& strip,
                      PanelId panel, float x) {
  std::size_t index = 0;
  auto marker = strip.bounds();
  marker.size.width = 3;
  for (std::size_t i = 0; i < strip.tabs().size(); ++i) {
    if (strip.tabs()[i].id == panel) continue;
    const auto rect = strip.tab_rect(i);
    if (x < rect.origin.x + rect.size.width / 2) {
      marker.origin.x = rect.origin.x;
      break;
    }
    marker.origin.x = rect.origin.x + rect.size.width - 3;
    ++index;
  }
  marker.origin.x = std::clamp(marker.origin.x, strip.bounds().origin.x,
      strip.bounds().origin.x + std::max(0.0F, strip.bounds().size.width - marker.size.width));
  return {window, {group, DockEdge::center, index}, marker};
}

} // namespace

std::optional<DockPreview> DockHost::State::pick(PanelId panel, Point p) const {
  if (!contains(bounds, p) || panes.empty()) return {};
  const auto& layout = session.layout();
  const auto outer = edge_at(bounds, p, 8);
  if (outer != DockEdge::center) {
    const auto group = panes.front().group;
    const auto* tabs = layout.tabs(group);
    if (!tabs || tabs->panels.empty() ||
        (panes.size() == 1 && tabs->panels.size() == 1 && tabs->active == panel)) return {};
    return DockPreview{window, {.group = group, .edge = outer, .outer = true},
                       highlight(bounds, outer, 0.25F)};
  }
  for (const auto& pane : panes) {
    if (!contains(pane.bounds, p)) continue;
    const auto& strip = strips.at(pane.group);
    if (contains(strip.bounds(), p)) return insertion(window, pane.group, strip, panel, p.x);
    const float band = std::min({56.0F, pane.content.size.width * 0.25F,
                                 pane.content.size.height * 0.25F});
    const auto edge = pane.active ? edge_at(pane.content, p, band) : DockEdge::center;
    if (edge != DockEdge::center && strip.tabs().size() == 1 && pane.active == panel) return {};
    return DockPreview{window, {pane.group, edge}, highlight(pane.bounds, edge, 0.5F)};
  }
  return {};
}

std::optional<DockPreview> DockHost::hit_test(PanelId panel, Point point) const {
  return state_->pick(panel, point);
}

std::optional<DockPreview> DockHost::preview() const { return state_->target; }

} // namespace cgpui

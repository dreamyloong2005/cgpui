#include "cgpui/dock/persistence.hpp"

#include "model_internal.hpp"

#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>

namespace cgpui {

std::string encode_dock_layout(const DockLayout& layout) {
  if (!layout.valid()) return {};
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << "CGPUI-DOCK 1 " << layout.windows.size() << ' ' << layout.nodes.size() << '\n';
  for (const auto& [id, window] : layout.windows) {
    const auto [origin, size] = window.bounds;
    out << "W " << id << ' ' << window.root << ' ' << window.focus << ' '
        << window.maximized << ' ' << origin.x << ' ' << origin.y << ' '
        << size.width << ' ' << size.height << '\n';
  }
  for (const auto& [id, node] : layout.nodes) {
    if (const auto* tabs = std::get_if<DockTabs>(&node)) {
      out << "T " << id << ' ' << tabs->active << ' ' << tabs->panels.size();
      for (auto panel : tabs->panels) out << ' ' << panel;
    } else {
      const auto& split = std::get<DockSplit>(node);
      out << (split.axis == DockAxis::horizontal ? "H " : "V ") << id << ' '
          << split.fraction << ' ' << split.first << ' ' << split.second;
    }
    out << '\n';
  }
  return out.str();
}

std::optional<DockLayout> decode_dock_layout(std::string_view bytes) {
  if (bytes.size() > 512 * 1024) return {};
  std::istringstream in{std::string(bytes)};
  in.imbue(std::locale::classic());
  std::string magic;
  unsigned version;
  std::size_t windows, nodes;
  if (!(in >> magic >> version >> windows >> nodes) || magic != "CGPUI-DOCK" ||
      version != 1 || windows > dock_detail::max_windows || nodes > dock_detail::max_nodes)
    return {};
  DockLayout layout{{}, {}};
  char tag;
  for (std::size_t i = 0; i < windows; ++i) {
    DockWindowId id;
    DockWindow w;
    auto& [origin, size] = w.bounds;
    if (!(in >> tag >> id >> w.root >> w.focus >> w.maximized >> origin.x >> origin.y
             >> size.width >> size.height) || tag != 'W' || !layout.windows.emplace(id, w).second)
      return {};
  }
  std::size_t remaining = dock_detail::max_panels;
  for (std::size_t i = 0; i < nodes; ++i) {
    DockNodeId id;
    if (!(in >> tag >> id) || layout.nodes.contains(id)) return {};
    if (tag == 'T') {
      DockTabs tabs;
      std::size_t count;
      if (!(in >> tabs.active >> count) || count > remaining) return {};
      remaining -= count;
      tabs.panels.resize(count);
      for (auto& panel : tabs.panels)
        if (!(in >> panel)) return {};
      layout.nodes.emplace(id, std::move(tabs));
    } else if (tag == 'H' || tag == 'V') {
      DockSplit split{};
      split.axis = tag == 'H' ? DockAxis::horizontal : DockAxis::vertical;
      if (!(in >> split.fraction >> split.first >> split.second)) return {};
      layout.nodes.emplace(id, split);
    } else return {};
  }
  if (!(in >> std::ws).eof() || !layout.valid()) return {};
  return layout;
}

Rect fit_dock_window(Rect saved, std::span<const Rect> areas) {
  if (areas.empty()) return saved;
  auto overlap = [saved](Rect area) {
    const float width = std::min(saved.origin.x + saved.size.width, area.origin.x + area.size.width) -
                        std::max(saved.origin.x, area.origin.x);
    const float height = std::min(saved.origin.y + saved.size.height, area.origin.y + area.size.height) -
                         std::max(saved.origin.y, area.origin.y);
    return std::max(0.0F, width) * std::max(0.0F, height);
  };
  const auto area = *std::ranges::max_element(areas, {}, overlap);
  saved.size.width = std::min(saved.size.width, area.size.width);
  saved.size.height = std::min(saved.size.height, area.size.height);
  saved.origin.x = std::clamp(saved.origin.x, area.origin.x,
      area.origin.x + (area.size.width - saved.size.width));
  saved.origin.y = std::clamp(saved.origin.y, area.origin.y,
      area.origin.y + (area.size.height - saved.size.height));
  return saved;
}

} // namespace cgpui

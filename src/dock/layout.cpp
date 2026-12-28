#include "host_internal.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace cgpui {

DockHost::DockHost(DockSession& session, DockWindowId window, DockHostOptions options)
    : state_(std::make_unique<State>(State{session, window, std::move(options)})) {}
DockHost::~DockHost() = default;

std::span<const DockPane> DockHost::panes() const { return state_->panes; }

std::optional<Rect> DockHost::tab_rect(PanelId panel) const {
  for (const auto& [id, strip] : state_->strips)
    if (const auto index = strip.index_of(panel)) return strip.tab_rect(*index);
  return {};
}

Size DockHost::State::measure(DockNodeId id) {
  const auto& node = session.layout().nodes.at(id);
  auto& size = minima[id];
  if (const auto* split = std::get_if<DockSplit>(&node)) {
    const auto a = measure(split->first);
    const auto b = measure(split->second);
    size = split->axis == DockAxis::horizontal
        ? Size{a.width + b.width + 1, std::max(a.height, b.height)}
        : Size{std::max(a.width, b.width), a.height + b.height + 1};
  } else {
    size = {std::max(1.0F, options.minimum.width), std::max(34.0F, options.minimum.height)};
  }
  return size;
}

void DockHost::State::place_tabs(DockNodeId id, const DockTabs& tabs, Rect area,
                                 const WorkbenchTheme& theme) {
  auto [it, created] = strips.try_emplace(id);
  auto& strip = it->second;
  if (created) strip.on_event([this](const TabStripEvent& event) {
    if (event.kind == TabStripEventKind::select) session.select(event.tab);
    if (event.kind == TabStripEventKind::close) session.close(event.tab);
  });
  const bool changed = !std::ranges::equal(strip.tabs(), tabs.panels, {}, &TabItem::id);
  if (changed) {
    std::vector<TabItem> items;
    items.reserve(tabs.panels.size());
    for (auto panel : tabs.panels) items.push_back(session.panel(panel));
    strip.set_tabs(std::move(items));
  }
  const float height = std::min(area.size.height, 34.0F);
  const bool narrower = area.size.width < strip.bounds().size.width;
  strip.layout({area.origin, {area.size.width, height}}, scale, theme);
  if (tabs.active && (changed || strip.selected() != tabs.active || narrower))
    strip.set_selected(tabs.active);
  panes.push_back({id, tabs.active, area, {{area.origin.x, area.origin.y + height},
                                         {area.size.width, area.size.height - height}}});
}

void DockHost::State::place(DockNodeId id, Rect area, const WorkbenchTheme& theme) {
  const auto& node = session.layout().nodes.at(id);
  if (const auto* tabs = std::get_if<DockTabs>(&node)) {
    place_tabs(id, *tabs, area, theme);
    return;
  }
  const auto& split = std::get<DockSplit>(node);
  const bool horizontal = split.axis == DockAxis::horizontal;
  const auto extent = [horizontal](Size size) { return horizontal ? size.width : size.height; };
  // If the whole window is too small, shrink both minima proportionally.
  const float a = extent(minima.at(split.first)), b = extent(minima.at(split.second));
  const float factor = std::clamp((extent(area.size) - 2) / (a + b), 0.0F, 1.0F);
  const float first = factor * a, second = factor * b;
  auto it = dividers.find(id);
  if (it == dividers.end() || it->second.axis != split.axis ||
      it->second.first_min != first || it->second.second_min != second) {
    Splitter splitter({.axis = horizontal ? SplitterAxis::horizontal : SplitterAxis::vertical},
                      {{.min_size = first}, {.min_size = second}});
    splitter.on_change([this, id](const SplitterChange& change) {
      // Moves already publish the live fraction. A capture loss can also
      // finish the old splitter after a different layout has been restored.
      if (change.source == SplitterChangeSource::pointer && change.finished) return;
      session.resize(id, change.fractions.front());
    });
    it = dividers.insert_or_assign(id, Divider{split.axis, first, second, std::move(splitter)}).first;
  }
  auto& splitter = it->second.splitter;
  if (splitter.fractions().front() != split.fraction)
    splitter.set_fractions(std::array{split.fraction, 1 - split.fraction});
  splitter.layout(area, scale);
  place(split.first, splitter.pane_rect(0), theme);
  place(split.second, splitter.pane_rect(1), theme);
}

void DockHost::layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme) {
  auto& s = *state_;
  s.bounds = bounds;
  s.scale = scale;
  const auto previous_count = s.panes.size();
  const auto focus_index = [&] {
    return std::ranges::find(s.panes, s.last_focus, &DockPane::group) - s.panes.begin();
  };
  const auto previous_focus = focus_index();
  s.panes.clear();
  const auto& layout = s.session.layout();
  const auto owner = layout.windows.find(s.window);
  if (owner != layout.windows.end()) {
    const auto& window = owner->second;
    const auto root = window.maximized ? window.focus : window.root;
    s.request_focus = s.request_focus || window.focus != s.last_focus;
    s.last_focus = window.focus;
    if (s.measured_root != root || s.measured_revision != s.session.revision()) {
      s.minima.clear();
      s.measure(root);
      s.measured_root = root;
      s.measured_revision = s.session.revision();
    }
    s.place(root, bounds, theme);
    // Stable routing IDs are assigned by tree order, not DockNodeId.
    // A move can collapse and recreate the same group ID on the opposite
    // side. The old strip's element ID now belongs to its neighbour.
    s.request_focus = s.request_focus || previous_count != s.panes.size() ||
                      previous_focus != focus_index();
  } else {
    s.measured_root = 0;
    s.minima.clear();
  }
  std::erase_if(s.dividers, [&](const auto& item) {
    return !s.minima.contains(item.first) || layout.tabs(item.first);
  });
  std::erase_if(s.strips, [&](const auto& item) {
    return !s.minima.contains(item.first) || !layout.tabs(item.first);
  });
}

} // namespace cgpui

#include "panels.hpp"

#include "period.hpp"
#include "../dock/workspace.hpp"

#include <algorithm>
#include <utility>

namespace lab::workbench {
using namespace cgpui;

Panels::Panels(const std::filesystem::path& file)
    : picker({.today = {2024, 2, 28}, .mode = DateMode::range, .locale = DateLocale::chinese}),
      ledger(file) {}

std::vector<TabItem> Panels::tabs() const {
  return {{.id = dates, .title = "Posting dates", .closable = false},
          {.id = records, .title = "Ledger", .closable = false}};
}

DockLayout Panels::initial() const {
  return {.nodes = {{1, DockTabs{{dates}, dates}}, {2, DockTabs{{records}, records}},
                    {3, DockSplit{DockAxis::horizontal, 0.34F, 1, 2}}},
          .windows = {{dock_main, DockWindow{3, 2, false, {{80, 80}, {1200, 700}}}}}};
}

Size Panels::floating_size() const { return {800, 560}; }

void Panels::changed(dock::Workspace& workspace) {
  const auto& layout = workspace.session.layout();
  const auto visible = [&](PanelId panel, const Mount& mount) {
    const auto group = layout.group_of(panel);
    if (!group || group != mount.group || layout.tabs(group)->active != panel) return false;
    const auto id = layout.window_of(group);
    const auto& w = layout.windows.at(id);
    return (!w.maximized || w.focus == group) && workspace.windows.contains(id) &&
           workspace.windows.at(id) == mount.owner;
  };
  // Never retain a ViewContext. Retire transient input on its original
  // platform window, even when another window initiated the layout change.
  if (table_.owner.value && !visible(records, table_)) {
    Window(*workspace.runtime, table_.owner).with_context([&](const ViewContext& cx) { ledger.cancel(cx); });
    collect_cancellations();
    table_ = {};
  }
  if (calendar_.owner.value && !visible(dates, calendar_)) {
    Window(*workspace.runtime, calendar_.owner).with_context([&](const ViewContext& cx) {
      picker.handle_event(WindowFocused{false}, cx);
    });
    collect_cancellations();
    calendar_ = {};
    calendar_ready_ = false;
  }
  ime_.prune(workspace);
}

void Panels::apply(dock::Workspace& workspace) {
  const auto value = picker.value();
  if (value == applied_) return;
  applied_ = value;
  const auto filter = period_filter(value);
  if (ledger.grid.query().filter != filter) {
    if (table_.owner.value)
      Window(*workspace.runtime, table_.owner).with_context([&](const ViewContext& cx) { ledger.cancel(cx); });
    ledger.filter(filter);
  }
  workspace.redraw();
}

void Panels::append(dock::Workspace& workspace, DockWindowId window, const DockHost& host,
                    WidgetTreeBuilder& builder, const ViewContext& cx) {
  if (window == dock_main) ledger.bind(cx, [&workspace] { workspace.redraw(); });
  const auto& windows = workspace.session.layout().windows;
  if (!windows.contains(window) || !workspace.windows.contains(window) ||
      workspace.windows.at(window) != cx.window_runtime_id) return;
  // Accessibility actions can update the picker without passing through event().
  apply(workspace);
  for (const auto& pane : host.panes()) {
    if (!pane.active) continue;
    auto& mount = pane.active == dates ? calendar_ : table_;
    const bool entered = mount.owner != cx.window_runtime_id;
    const auto& placement = windows.at(window);
    const bool focused = placement.focus == pane.group;
    const bool keep = std::exchange(mount.keep_focus, false);
    const bool focus = focused && !keep && (entered || !mount.focused);
    const bool toggled = mount.maximized != placement.maximized;
    if (keep && focused) builder.request_focus(nullptr); // retain the clicked field or Tab target
    mount = {.owner = cx.window_runtime_id, .group = pane.group,
             .focused = focused, .maximized = placement.maximized};
    auto [p, size] = pane.content;
    if (pane.active == dates) {
      if (entered) picker.handle_event(WindowFocused{true}, cx);
      const float width = std::min(460.0F, size.width - 24);
      const float height = std::min(510.0F, size.height - 24);
      const bool was_ready = calendar_ready_;
      const bool retain = toggled && !entered && focused && was_ready && picker.has_focus(cx);
      calendar_ready_ = picker.layout({{p.x + (size.width - width) / 2, p.y + 12}, {width, height}});
      const auto append = [&] {
        const bool restored = focused && !was_ready && calendar_ready_ && !host.divider_focused();
        picker.append_elements(builder, builder.root(), focus || restored);
      };
      if (retain) builder.preserve_focus(append);
      else append();
      if (focused && was_ready && !calendar_ready_) host.fallback_to_tabs(builder);
    } else {
      // The calendar's stable nodes disappear below its minimum width.
      // Preserve the focused widget, not a recycled numeric element ID.
      const bool retain = !entered && focused && ledger.grid.has_focus(cx);
      ledger.append(cx, builder, {{p.x, p.y + 44}, {size.width, std::max(0.0F, size.height - 76)}},
                    focus || retain);
    }
  }
}

void Panels::sync(const ViewContext& cx) {
  if (calendar_.owner == cx.window_runtime_id) picker.sync_focus(cx);
  if (table_.owner == cx.window_runtime_id) ledger.sync(cx);
}

} // namespace lab::workbench

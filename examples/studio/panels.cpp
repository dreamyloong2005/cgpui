#include "panels.hpp"
#include "../dock/workspace.hpp"

#include <algorithm>
#include <utility>

namespace lab::studio {
using namespace cgpui;

void Panels::hide(PanelId id, const ViewContext& cx) {
  if (id == paper || id == islands) postponed_.reset();
  if (id == video) return movie.hide(cx);
  (void)route(id, WindowFocused{false}, cx);
  if (id == paper) book.reader.suspend(cx);
  if (id == islands) (void)atlas.map.layout({}, cx); // cancel demand; retain tiles
  if (id == notes) {
    (void)notebook.workspace.layout({}, cx.scale, workbench_theme(cx.runtime.system_appearance()));
    notebook.workspace.sync_focus(cx); // clear IME placement on the old window
  }
  collect_ime(id, cx.window_runtime_id);
}

void Panels::changed(dock::Workspace& workspace) {
  const auto& layout = workspace.session.layout();
  for (auto it = mounts_.begin(); it != mounts_.end();) {
    const auto id = it->first;
    const auto group = layout.group_of(id);
    const auto window = layout.window_of(group);
    const auto& mount = it->second;
    if (group && group == mount.group && layout.tabs(group)->active == id &&
        (!layout.windows.at(window).maximized || layout.windows.at(window).focus == group) &&
        workspace.windows.contains(window) && workspace.windows.at(window) == mount.owner) {
      ++it;
      continue;
    }
    const auto old = mount.owner;
    it = mounts_.erase(it);
    Window(*workspace.runtime, old).with_context([&](const ViewContext& cx) { hide(id, cx); });
  }
  ime_.prune(workspace);
}

bool Panels::place(PanelId id, Rect area, WidgetTreeBuilder& tree, const ViewContext& cx, bool focus) {
  const auto widget = [&](auto& control, bool valid) {
    if (valid) control.append_elements(tree, tree.root(), focus);
    return valid;
  };
  switch (id) {
    case table: return widget(data.grid, data.ready = data.grid.layout(area));
    case plot:
      plot_layout_frame_ = cx.frame_index;
      return widget(signal.chart, signal.ready = signal.chart.layout(area, cx.scale));
    case notes:
      return widget(notebook.workspace, notebook.workspace.layout(area, cx.scale,
                    workbench_theme(cx.runtime.system_appearance())));
    case paper:
      if (!configured_) return false;
      if (area.size.width < 32 || area.size.height < 32) {
        book.reader.suspend(cx);
        return false;
      }
      return widget(book.reader, book.reader.layout(area, cx));
    case islands: return widget(atlas.map, atlas.map.layout(area, cx));
    case video: return movie.append(area, tree, cx, focus);
    case orbit: return widget(object.model, object.model.layout(area, cx.scale));
    case dates: {
      const float width = std::min(area.size.width - 20, 446.0F);
      const float height = std::min(area.size.height - 20, 480.0F);
      const Point start{area.origin.x + (area.size.width - width) / 2, area.origin.y + 10};
      return widget(calendar, calendar.layout({start, {width, height}}));
    }
    default: return false;
  }
}

void Panels::budget(const ViewContext& cx) {
  if (postponed_ && postponed_->runtime_id() == cx.window_runtime_id) postponed_.reset();
  const auto visible = [&](Panel id) { return owner(id) == cx.window_runtime_id && ready(id); };
  if (!visible(islands) || !visible(paper)) return;
  // One shared Q1 slot. Alternate the first reservation on contention,
  // independent of which pane Dock paints first.
  resources::UploadBudget limit{16 * 1024 * 1024, 1};
  if (turn_) atlas.map.reserve_uploads(limit);
  book.reader.reserve_uploads(limit);
  if (!turn_) atlas.map.reserve_uploads(limit);
  // A presentation retry may run layout repeatedly without entering paint.
  // Commit this turn and schedule the next one only on actual paint.
  if (limit.deferred) postponed_ = cx.current_window();
}

void Panels::append(dock::Workspace& workspace, DockWindowId window, const DockHost& host,
                    WidgetTreeBuilder& builder, const ViewContext& cx) {
  const auto& windows = workspace.session.layout().windows;
  if (!windows.contains(window) || !workspace.windows.contains(window) ||
      workspace.windows.at(window) != cx.window_runtime_id) return;
  const auto& placement = windows.at(window);
  for (const auto& pane : host.panes()) {
    if (!pane.active) continue;
    auto& m = mounts_[pane.active];
    const bool entering = m.owner != cx.window_runtime_id;
    const bool focused = placement.focus == pane.group;
    // Dock can redirect Ctrl+Tab before the new focus ID is installed.
    if (pane.active == plot && !focused) signal.chart.clear_keyboard_pick();
    const bool clicked = std::exchange(m.clicked, false);
    if (focused && clicked) builder.request_focus(nullptr);
    if (entering && pane.active == dates) calendar.handle_event(WindowFocused{true}, cx);
    const bool focus = focused && !clicked &&
        (entering || !m.focused || (!m.ready && !host.divider_focused()));
    // Maximizing a pane or resizing past a neighbour's minimum size can
    // renumber every widget. Restore the actual field, not the default.
    const auto [p, size] = pane.content;
    const bool moved = p.x != m.bounds.origin.x || p.y != m.bounds.origin.y ||
                       size.width != m.bounds.size.width || size.height != m.bounds.size.height;
    bool valid = false;
    const auto append = [&] { valid = place(pane.active, pane.content, builder, cx, focus); };
    if (focused && !entering && m.ready && (m.focused || clicked) &&
        (moved || m.maximized != placement.maximized))
      builder.preserve_focus(append);
    else append();
    if (focused && !valid && m.ready) host.fallback_to_tabs(builder);
    if (m.ready && !valid && m.captured) hide(pane.active, cx);
    m = {.owner = cx.window_runtime_id, .group = pane.group, .bounds = pane.content,
         .ready = valid, .focused = focused, .captured = valid && m.captured,
         .maximized = placement.maximized};
  }
  budget(cx);
}

} // namespace lab::studio

#include "host_internal.hpp"

#include "cgpui/ui/paint.hpp"

namespace cgpui {

void DockHost::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent) {
  auto& s = *state_;
  for (auto& [id, divider] : s.dividers) divider.splitter.append_elements(builder, parent);
  for (const auto& pane : s.panes) {
    auto& strip = s.strips.at(pane.group);
    strip.append_elements(builder, parent);
    if (s.request_focus && pane.group == s.last_focus) strip.request_focus(builder);
    if (pane.active) {
      builder.add(parent, WidgetNode{.name = s.session.panel(pane.active).title,
                                     .bounds = pane.content, .hit_testable = true});
    }
  }
  s.request_focus = false;
}

bool DockHost::divider_focused() const {
  for (const auto& [id, divider] : state_->dividers)
    if (divider.splitter.focused_divider()) return true;
  return false;
}

void DockHost::fallback_to_tabs(WidgetTreeBuilder& builder) const {
  const auto& s = *state_;
  const auto owner = builder.focused_element();
  // Shrinking a pane with the keyboard or a drag must not take focus
  // away from the divider. Tab traversal may also be on another strip.
  if (!owner || !s.strips.contains(s.last_focus) || divider_focused()) return;
  for (const auto& [id, strip] : s.strips)
    if (strip.element_id() == owner) return;
  s.strips.at(s.last_focus).request_focus(builder);
}

void DockHost::paint(PaintList& list, const WorkbenchTheme& theme, const DockPainter& paint_panel,
                     std::optional<DockPreview> external) const {
  const auto& s = *state_;
  list.push_clip(s.bounds);
  for (const auto& pane : s.panes) {
    list.fill_rect(pane.content, theme.tab_active);
    if (paint_panel && pane.active) {
      list.push_clip(pane.content);
      paint_panel(list, pane.active, pane.content);
      list.pop_clip();
    }
    s.strips.at(pane.group).paint(list, theme);
  }
  for (const auto& [id, divider] : s.dividers) divider.splitter.paint(list, theme);
  const auto& target = external ? external : s.target;
  if (target && target->window == s.window) {
    Color overlay = theme.accent;
    overlay.a = 0.2F;
    list.fill_rect(target->bounds, overlay);
    list.stroke_rounded_rect(target->bounds, theme.accent, {}, 2);
  }
  list.pop_clip();
}

} // namespace cgpui

#pragma once

#include "cgpui/dock/host.hpp"
#include "cgpui/ui/view.hpp"

namespace lab::dock {

class Workspace;

// Example-level extension point. The content outlives Workspace and is shared
// by every Scene. The session owns placement; the content owns the models.
class Content {
 public:
  virtual ~Content() = default;
  virtual std::vector<cgpui::TabItem> tabs() const = 0;
  virtual cgpui::DockLayout initial() const = 0;
  virtual cgpui::Size floating_size() const = 0;
  virtual void changed(Workspace& workspace) = 0;
  virtual void append(Workspace& workspace, cgpui::DockWindowId window, const cgpui::DockHost& host,
                      cgpui::WidgetTreeBuilder& builder, const cgpui::ViewContext& cx) = 0;
  virtual void sync(const cgpui::ViewContext& cx) = 0;
  virtual void paint(cgpui::PaintList& list, cgpui::PanelId panel, cgpui::Rect bounds,
                     const cgpui::WorkbenchTheme& theme) = 0;
  virtual cgpui::EventResult event(Workspace& workspace, const cgpui::PlatformEvent& event,
                                   const cgpui::ViewContext& cx) = 0;
};

} // namespace lab::dock

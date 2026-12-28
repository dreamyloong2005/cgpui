#pragma once

#include "../data_grid/ledger_scene.hpp"
#include "../dock/content.hpp"
#include "../dock/panel_ime.hpp"
#include "cgpui/dates/picker.hpp"

namespace lab::workbench {

class Panels final : public dock::Content {
 public:
  explicit Panels(const std::filesystem::path& file);
  std::vector<cgpui::TabItem> tabs() const override;
  cgpui::DockLayout initial() const override;
  cgpui::Size floating_size() const override;
  void changed(dock::Workspace& workspace) override;
  void append(dock::Workspace& workspace, cgpui::DockWindowId window, const cgpui::DockHost& host,
              cgpui::WidgetTreeBuilder& builder, const cgpui::ViewContext& cx) override;
  void sync(const cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::PanelId panel, cgpui::Rect bounds,
             const cgpui::WorkbenchTheme& theme) override;
  cgpui::EventResult event(dock::Workspace& workspace, const cgpui::PlatformEvent& event,
                           const cgpui::ViewContext& cx) override;

  cgpui::DatePicker picker;
  grid::LedgerScene ledger;

 private:
  static constexpr cgpui::PanelId dates = 101, records = 102;
  struct Mount {
    cgpui::WindowRuntimeId owner;
    cgpui::DockNodeId group = 0;
    bool focused = false;
    bool keep_focus = false;
    bool maximized = false;
  };
  Mount calendar_, table_;
  bool calendar_ready_ = false;
  std::optional<cgpui::DateRange> applied_;
  dock::PanelIme ime_;
  void collect_cancellations();
  void apply(dock::Workspace& workspace);
};

} // namespace lab::workbench

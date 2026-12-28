#pragma once

#include "../charts/scene.hpp"
#include "../data_grid/scene.hpp"
#include "../dock/content.hpp"
#include "../dock/panel_ime.hpp"
#include "../maps_scene/scene.hpp"
#include "../markdown/scene.hpp"
#include "../pdf/scene.hpp"
#include "../scene3d/scene.hpp"
#include "playback.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/dates/picker.hpp"

#include <optional>

namespace lab::studio {

enum class Group { data, documents, field, contention, journal, stream };
enum Panel : cgpui::PanelId { table = 301, plot, notes, paper, islands, video, orbit, dates };

struct Files {
  std::filesystem::path document, library, movie;
};

Files environment();
cgpui::DockLayout layout_for(Group group);

// One document/model per panel across all windows. Only mounted panels
// contribute nodes, run jobs or receive events.
class Panels final : public dock::Content {
 public:
  explicit Panels(Files files);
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
  [[nodiscard]] cgpui::WindowRuntimeId owner(Panel id) const;
  [[nodiscard]] bool ready(Panel id) const;

  grid::Scene data{true};
  charts::Scene signal;
  markdown::Scene notebook;
  pdf::Scene book;
  maps::Scene atlas;
  Playback movie;
  scene3d::Scene object;
  cgpui::DatePicker calendar{{.today = {2024, 2, 28}, .mode = cgpui::DateMode::range}};
  std::size_t deferred = 0;

 private:
  struct Mount {
    cgpui::WindowRuntimeId owner;
    cgpui::DockNodeId group;
    cgpui::Rect bounds;
    bool ready, focused, clicked = false, captured = false, maximized = false;
  };
  std::map<cgpui::PanelId, Mount> mounts_;
  bool configured_;
  bool turn_ = false;
  cgpui::WindowRuntimeId plot_window_{};
  int plot_layout_frame_ = 0, plot_paint_frame_ = 0;
  std::optional<cgpui::Window> postponed_;
  dock::PanelIme ime_;
  void collect_ime(cgpui::PanelId id, cgpui::WindowRuntimeId window);
  bool place(cgpui::PanelId id, cgpui::Rect bounds, cgpui::WidgetTreeBuilder& builder,
             const cgpui::ViewContext& cx, bool focus);
  void hide(cgpui::PanelId id, const cgpui::ViewContext& cx);
  void budget(const cgpui::ViewContext& cx);
  cgpui::EventResult route(cgpui::PanelId id, const cgpui::PlatformEvent& event,
                           const cgpui::ViewContext& cx);
};

} // namespace lab::studio

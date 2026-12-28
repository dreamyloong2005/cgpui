#pragma once

#include "desktop.hpp"
#include "content.hpp"
#include "cgpui/dock/host.hpp"
#include "cgpui/ui/runtime.hpp"
#include "cgpui/ui/text_model.hpp"

#include <array>
#include <filesystem>

namespace lab::dock {

enum class PlacementTarget { fit, restore };

class Workspace {
 public:
  explicit Workspace(const Desktop& desktop = native_desktop(), Content* content = nullptr);
  void start(const cgpui::ViewContext& cx);
  bool refresh_displays();
  bool restore(cgpui::DockLayout layout);
  bool replace_panels(cgpui::DockLayout layout);
  [[nodiscard]] bool native_drop_available() const;
  [[nodiscard]] const Desktop& desktop() const;
  [[nodiscard]] std::optional<PlacementTarget> pending_placement(
      cgpui::DockWindowId id, cgpui::WindowRuntimeId runtime_id) const;
  void prepare(cgpui::WindowOptions& options);
  void attach(cgpui::AppContext& app, cgpui::WindowRuntimeId main = {});
  void redraw();
  bool profile(const cgpui::KeyboardKey& key);
  cgpui::DockLayout snapshot() const;
  bool load();
  std::optional<cgpui::DockPreview> outside(
      cgpui::DockWindowId source, cgpui::PanelId panel, cgpui::Point point) const;

  cgpui::WindowRuntime* runtime = nullptr;
  Content* const content;
  std::map<cgpui::DockWindowId, cgpui::WindowRuntimeId> windows;
  cgpui::DockSession session;
  std::map<cgpui::PanelId, cgpui::TextModel> documents;
  std::optional<cgpui::DockPreview> preview;
  std::filesystem::path file;
  std::string status;
  System system = System::unavailable;
  std::uint64_t generation = 0;

 private:
  enum class DisplaySample { unavailable, unchanged, changed };
  struct Placement {
    cgpui::WindowRuntimeId runtime;
    PlacementTarget target;
  };
  const Desktop& desktop_;
  std::vector<cgpui::DockDisplay> displays_;
  std::map<cgpui::DockWindowId, Placement> placements_;
  bool started_ = false;
  bool updating_ = false;
  bool outputs_current_ = false;
  DisplaySample sample_displays();
  void recover(bool restoring);
  bool place_windows(bool deferred);
  const cgpui::WindowRuntimeRecord* record(cgpui::DockWindowId id) const;
  cgpui::DockLayout initial() const;
  bool accepts(const cgpui::DockLayout& layout) const;
  std::optional<cgpui::DockLayout> startup_;
  bool open(cgpui::DockWindowId id, cgpui::Rect bounds);
  void retire(cgpui::DockWindowId id);
  bool confirm(cgpui::PanelId panel);
  std::array<std::optional<cgpui::DockLayout>, 2> profiles_;
};

class Scene final : public cgpui::View {
 public:
  Scene(Workspace& workspace, cgpui::DockWindowId window);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                 const cgpui::ViewContext& cx) override;
  cgpui::DockHost host;

 private:
  Workspace& workspace_;
  cgpui::DockWindowId id_;
  cgpui::WorkbenchTheme theme_;
  std::uint64_t generation_ = 0;
  std::optional<cgpui::ElementId> synced_focus_;
  void synchronize(const cgpui::ViewContext& cx);
  void sync_editors(const cgpui::ViewContext& cx);
};

std::unique_ptr<Scene> make_workspace(Workspace& workspace, cgpui::DockWindowId id = cgpui::dock_main);

} // namespace lab::dock

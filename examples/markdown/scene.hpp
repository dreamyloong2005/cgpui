#pragma once

#include "cgpui/markdown/workspace.hpp"
#include "cgpui/ui/view.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <filesystem>
#include <memory>
#include <string_view>

namespace lab::markdown {

class Scene final : public cgpui::View {
 public:
  Scene();
  explicit Scene(const std::filesystem::path& input, std::filesystem::path new_copy = {});
  [[nodiscard]] bool loaded() const;
  [[nodiscard]] std::string_view status() const;
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::markdown::Workspace workspace;
  bool ready = false;

 private:
  void export_copy();

  cgpui::WorkbenchTheme theme_;
  std::filesystem::path output_;
  std::string_view status_;
  bool local_ = false;
  bool loaded_ = false;
  bool first_ = true;
};

std::unique_ptr<Scene> make_markdown();

} // namespace lab::markdown

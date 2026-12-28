#pragma once

#include "generated.hpp"
#include "cgpui/data_grid/grid.hpp"
#include "cgpui/ui/view.hpp"

namespace lab::grid {

class Scene final : public cgpui::View {
 public:
  explicit Scene(bool reuse_overlap);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                 const cgpui::ViewContext& cx) override;

  Generated data;
  cgpui::DataGrid grid;
  bool ready = false;
  double layout_ms = 0;

 private:
  cgpui::WorkbenchTheme theme_;
  bool frozen_ = true;
  bool first_ = true;
};

std::unique_ptr<Scene> make_billion(bool reuse_overlap = true);

} // namespace lab::grid

#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/view.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <cstddef>
#include <memory>

namespace lab::charts {

class Scene final : public cgpui::View {
 public:
  Scene();
  // Model update only. The host schedules the next render.
  bool append_signal(std::size_t count);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::charts::Series signal;
  cgpui::charts::Series reference;
  cgpui::charts::Chart chart{{0x43484731}};
  bool ready = false;

 private:
  cgpui::WorkbenchTheme theme_;
  cgpui::charts::Kind kind_ = cgpui::charts::Kind::line;
  bool first_ = true;
};

std::unique_ptr<Scene> make_charts();

} // namespace lab::charts

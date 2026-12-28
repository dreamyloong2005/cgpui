#pragma once

#include "cgpui/maps/map.hpp"
#include "cgpui/ui/view.hpp"

#include <memory>

namespace lab::maps {

class Scene final : public cgpui::View {
 public:
  Scene();
  explicit Scene(std::shared_ptr<const cgpui::maps::TileSource> source, bool fictional = false);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::maps::Map map;
  bool ready = false;

 private:
  bool fictional_;
  bool first_ = true;
  cgpui::WorkbenchTheme theme_;
};

} // namespace lab::maps

#pragma once

#include "cgpui/dates/picker.hpp"
#include "cgpui/ui/view.hpp"

namespace lab::dates {

class Scene final : public cgpui::View {
 public:
  Scene();
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::DatePicker single;
  cgpui::DatePicker range;
  bool ready = false;

 private:
  cgpui::WorkbenchTheme theme_;
  cgpui::Rect left_{};
  cgpui::Rect right_{};
  bool show_single_ = false;
  bool first_ = true;
};

std::unique_ptr<Scene> make_dates();

} // namespace lab::dates

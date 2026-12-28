#pragma once

#include "cgpui/ui/view.hpp"

namespace inspector {
class FlexScene final : public cgpui::View {
 public:
  explicit FlexScene(bool reverse);
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;

 private:
  bool reverse_;
};
} // namespace inspector

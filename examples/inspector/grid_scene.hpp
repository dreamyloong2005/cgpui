#pragma once

#include "cgpui/ui/view.hpp"

namespace inspector {
class GridScene final : public cgpui::View {
 public:
  explicit GridScene(bool rtl);
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;

 private:
  bool rtl_;
};
} // namespace inspector

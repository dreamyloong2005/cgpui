#pragma once

#include "cgpui/ui/view.hpp"

namespace lab {
class ButtonScene final : public cgpui::View {
 public:
  [[nodiscard]] bool active() const;
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList&, cgpui::Size) override;

 private:
  bool installed_ = false;
  bool active_ = false;
};
} // namespace lab

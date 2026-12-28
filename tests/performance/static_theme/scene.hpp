#pragma once

#include "reservation.hpp"
#include "cgpui/ui/view.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <array>

namespace lab::static_theme {

enum class Scenario { stable, alternate };

class Scene final : public cgpui::View {
 public:
  explicit Scene(Scenario scenario, Reservation reservation = Reservation::unchecked);
  // The first draw is frame zero. Advance once between successive draws.
  void advance();
  [[nodiscard]] bool valid_frame(unsigned index) const;
  [[nodiscard]] unsigned attempts() const;
  [[nodiscard]] bool dark() const;
  [[nodiscard]] cgpui::StaticElementTreeView tree() const;

  [[nodiscard]] bool supports_static_render() const override;
  cgpui::StaticElementTreeView render_static(cgpui::ViewContext& context) override;
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;

 private:
  static constexpr unsigned columns = 40, rows = 25, leaves = columns * rows;
  std::array<cgpui::StaticElementNode, leaves + 1> nodes_{};
  std::array<cgpui::ElementId, leaves> children_{};
  cgpui::WorkbenchTheme light_theme_, dark_theme_;
  Scenario scenario_;
  Reservation reservation_;
  unsigned index_ = 0, attempts_ = 0, paints_ = 0;
  bool valid_ = true;
};

} // namespace lab::static_theme

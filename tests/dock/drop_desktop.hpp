#pragma once

#include "../../examples/dock/desktop.hpp"

#include <span>
#include <string_view>

namespace dock_test {
struct DropReadout {
  std::string_view hit;
  std::string_view work;
};

// T2 only. Forward the same hit that drives Workspace::outside; don't ask
// the window system a second time after the decision.
class DropDesktop final : public lab::dock::Desktop {
 public:
  explicit DropDesktop(const Desktop& delegate);
  void begin();
  [[nodiscard]] DropReadout finish(std::uintptr_t root, std::uintptr_t source,
                                   std::span<const cgpui::DockDisplay> displays);
  lab::dock::System system(const Record&) const override;
  std::vector<cgpui::DockDisplay> displays(const Record&) const override;
  DisplayState display_state(const Record&) const override;
  std::optional<lab::dock::Frame> frame(const Record&) const override;
  std::uintptr_t hit(const Record&, cgpui::Point) const override;
  void prepare(cgpui::WindowOptions&, cgpui::Rect, const Record*) const override;
  bool apply(const Record&, cgpui::Rect) const override;

 private:
  const Desktop& delegate_;
  mutable unsigned calls_ = 0;
  mutable std::uintptr_t id_ = 0;
  mutable cgpui::Point point_;
  bool recording_ = false;
};
} // namespace dock_test

#pragma once

#include "cgpui/devtools/inspection.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/view.hpp"

namespace cgpui { struct AppContext; }

namespace inspection {

// A local consent surface owned by this demo, not by the read-only renderer.
class Host {
 public:
  void attach(cgpui::AppContext&);
  [[nodiscard]] cgpui::WindowRuntimeId tool() const;
  [[nodiscard]] cgpui::devtools::InspectionStatus presented() const;
  [[nodiscard]] bool target_ready() const;
  [[nodiscard]] std::optional<cgpui::devtools::InspectionSnapshot> read();

 private:
  class ConsentView;
  using Status = cgpui::devtools::InspectionStatus;
  std::unique_ptr<cgpui::FrameObserver> observer_;
  cgpui::devtools::InspectionSession grant_{true};
  cgpui::devtools::InspectionRequest request_;
  cgpui::WindowRuntimeId tool_;
  cgpui::TimerId timer_;
  Status painted_ = Status::disabled, presented_ = Status::disabled;
  bool prompt_visible_ = false, waiting_ = true;
  bool key(const cgpui::KeyboardKey&, const cgpui::ViewContext&);
  void refresh(cgpui::WindowRuntime&);
  void expire(const cgpui::ViewContext&);
};

} // namespace inspection

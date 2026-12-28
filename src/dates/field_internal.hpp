#pragma once

#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <string>
#include <string_view>

namespace cgpui {
struct WindowRuntimeContext;
}

namespace cgpui::dates_detail {

// A focused draft only. Calendar navigation and date validation belong to
// the picker; editing never normalizes a partially typed date.
class Field {
 public:
  explicit Field(std::string text);
  [[nodiscard]] std::string text() const;
  [[nodiscard]] bool composing() const;
  void layout(Rect bounds, const WindowRuntimeContext& cx);
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  void dismiss(const WindowRuntimeContext& cx);

 private:
  bool accepts(std::string_view incoming) const;
  bool keypress(const KeyboardKey& key, const WindowRuntimeContext& cx);
  void compose(const ImeComposition& event);
  void select(Point point, bool extend);

  // TextInputElement borrows a mutable model, even for its const paint().
  mutable TextModel model_;
  ScrollState scroll_;
  TextMeasurement line_;
  Style style_;
  Rect bounds_;
  Rect content_;
  bool selecting_ = false;
  bool dismissed_ = false;
  bool clipboard_busy_ = false;
};

} // namespace cgpui::dates_detail

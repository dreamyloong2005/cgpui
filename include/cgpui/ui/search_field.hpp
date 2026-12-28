#pragma once

#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <string_view>

namespace cgpui {
struct WindowRuntimeContext;

// Single-line, up to 4096 UTF-8 bytes. Invalid input leaves the committed
// text unchanged. The host owns focus, search commands,
// pointer capture and delivery of terminal IME events after a focus change.
class SearchField {
 public:
  void seed(std::string_view value);
  void select_all();
  [[nodiscard]] std::string_view text() const;
  [[nodiscard]] bool composing() const;
  // Call when retiring the field, even before installing a new tree.
  // Cancels preedit and in-flight clipboard edits, not committed text.
  void cancel();

  void layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme);
  void paint(PaintList& list, const WorkbenchTheme& theme, bool focused,
             std::string_view placeholder) const;
  void install_ime(const WindowRuntimeContext& cx) const;
  [[nodiscard]] bool input(const PlatformEvent& event, const WindowRuntimeContext& cx);
  void select(Point p, bool extend);

 private:
  bool accepts(std::string_view incoming) const;
  bool key(const KeyboardKey& event, const WindowRuntimeContext& cx);

  // TextInputElement borrows a mutable model even when only painting.
  mutable TextModel model_;
  TextMeasurement line_;
  ScrollState scroll_;
  Style style_;
  Rect bounds_, viewport_, content_;
  Rect anchor_, candidate_;
  bool clipboard_busy_ = false;
  bool clipboard_cancelled_ = false;
};

} // namespace cgpui

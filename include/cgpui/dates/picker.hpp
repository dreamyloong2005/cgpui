#pragma once

#include "cgpui/dates/selection.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <memory>

namespace cgpui {

struct DatePickerOptions {
  CivilDate today; // Required. No system clock, timezone or global locale.
  DateMode mode = DateMode::single;
  DateLocale locale = DateLocale::english;
  unsigned week_start = 1; // Sunday = 0
  DateRules rules;
  std::optional<DateRange> initial;
};

// Inline calendar. Use layout, append_elements, builder.install, sync_focus,
// then paint. Forward window events to handle_event on the same UI thread.
class DatePicker {
 public:
  explicit DatePicker(DatePickerOptions options);
  ~DatePicker();
  DatePicker(const DatePicker&) = delete;
  DatePicker& operator=(const DatePicker&) = delete;

  [[nodiscard]] std::optional<DateRange> value() const;
  [[nodiscard]] std::optional<CivilDate> anchor() const;
  [[nodiscard]] std::optional<DateRange> preview() const;
  [[nodiscard]] CivilDate cursor() const;
  [[nodiscard]] DateError error() const;
  [[nodiscard]] std::string draft(unsigned field = 0) const;

  // At least 300 x 380 logical pixels. Invalid bounds suppress painting and input.
  [[nodiscard]] bool layout(Rect bounds);
  [[nodiscard]] std::optional<Rect> day_rect(CivilDate day) const;
  [[nodiscard]] std::optional<Rect> field_rect(unsigned field = 0) const;
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus_calendar = false);
  void sync_focus(const WindowRuntimeContext& cx);
  [[nodiscard]] bool has_focus(const WindowRuntimeContext& cx) const;
  // A host multiplexing several editors can take responsibility for
  // draining the cancelled field's next IME result on its original window.
  [[nodiscard]] bool take_cancelled_preedit();
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui

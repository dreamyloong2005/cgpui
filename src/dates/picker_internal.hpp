#pragma once

#include "cgpui/dates/picker.hpp"
#include "field_internal.hpp"

#include <array>
#include <memory>
#include <string_view>

namespace cgpui::dates_detail {

enum class Action { back_year, back_month, next_month, next_year, today, last_week, clear };

struct Button {
  Action action;
  Rect bounds;
  std::string label;
  std::string name;
  bool enabled;
};

struct Day {
  CivilDate date;
  Rect bounds;
};

} // namespace cgpui::dates_detail

namespace cgpui {

struct DatePicker::State {
  CivilDate today;
  CivilDate minimum;
  CivilDate maximum;
  CivilDate cursor;
  DateLocale locale;
  unsigned week_start;
  DateSelection selection;
  std::array<std::string, 2> drafts;
  std::array<Rect, 2> fields{};
  std::array<ElementId, 2> ids{};
  ElementId calendar;
  Rect bounds{};
  std::vector<dates_detail::Day> days;
  std::vector<dates_detail::Button> buttons;
  std::optional<CivilDate> hover;
  std::optional<unsigned> return_to;
  std::optional<unsigned> editing;
  std::shared_ptr<dates_detail::Field> editor;
  bool focused = false;
  bool window_focused = true;
  bool retired_preedit = false;
  bool ready = false;
  bool request_calendar = false;

  explicit State(DatePickerOptions options);
  unsigned count() const;
  std::string local(std::string_view en, std::string_view zh) const;
  std::string caption() const;
  std::string status() const;
  std::optional<DateRange> preview() const;
  std::optional<CivilDate> hit_day(Point p) const;
  void restore();
  void reset_fields();
  void leave_field(const WindowRuntimeContext& cx);
  void focus_field(unsigned i, const WindowRuntimeContext& cx);
  void commit_fields(const WindowRuntimeContext& cx);
  void choose(CivilDate day);
  void invoke(dates_detail::Action action);
  void move(std::optional<CivilDate> date);
  void populate();
  bool navigate(const KeyboardKey& key);
  bool pointer(const PlatformEvent& event, const WindowRuntimeContext& cx);
  bool keyboard(const PlatformEvent& event, const WindowRuntimeContext& cx);
};

} // namespace cgpui

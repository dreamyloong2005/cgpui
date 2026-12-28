#include "picker_internal.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cgpui {

DatePicker::State::State(DatePickerOptions options)
    : today(options.today), minimum(options.rules.minimum), maximum(options.rules.maximum),
      locale(options.locale), week_start(options.week_start),
      selection(options.mode, std::move(options.rules)) {
  if (!valid_date(today) || week_start > 6 ||
      (locale != DateLocale::chinese && locale != DateLocale::english) ||
      (options.initial && !selection.apply(*options.initial)))
    throw std::invalid_argument("Invalid date picker options");
  restore();
}

DatePicker::DatePicker(DatePickerOptions options)
    : state_(std::make_shared<State>(std::move(options))) {}
DatePicker::~DatePicker() = default;

// Calendar geometry needs localized button names even without an editor.
// Keep the locale lookup independent of caption/status and IME rendering.
std::string DatePicker::State::local(std::string_view en, std::string_view zh) const {
  return std::string(locale == DateLocale::chinese ? zh : en);
}

unsigned DatePicker::State::count() const { return selection.mode() == DateMode::range ? 2 : 1; }
std::optional<DateRange> DatePicker::value() const { return state_->selection.value(); }
std::optional<CivilDate> DatePicker::anchor() const { return state_->selection.anchor(); }
CivilDate DatePicker::cursor() const { return state_->cursor; }
DateError DatePicker::error() const { return state_->selection.error(); }
std::optional<DateRange> DatePicker::preview() const { return state_->preview(); }

std::string DatePicker::draft(unsigned index) const {
  const auto& s = *state_;
  if (index >= s.count()) return {};
  return s.drafts[index];
}

std::optional<DateRange> DatePicker::State::preview() const {
  const auto start = selection.anchor();
  if (!start) return {};
  const auto end = hover.value_or(cursor);
  const DateRange range{std::min(*start, end), std::max(*start, end)};
  if (selection.validate(range) != DateError::none) return {};
  return range;
}

void DatePicker::State::reset_fields() {
  drafts = {};
  if (auto range = selection.value()) {
    drafts[0] = format_date(range->first, locale);
    if (count() == 2) drafts[1] = format_date(range->last, locale);
  }
}

void DatePicker::State::restore() {
  selection.cancel();
  hover.reset();
  cursor = selection.value() ? selection.value()->first : std::clamp(today, minimum, maximum);
  reset_fields();
  if (ready) populate();
}

void DatePicker::State::choose(CivilDate day) {
  hover.reset();
  if (selection.choose(day)) {
    cursor = day;
    if (auto start = selection.anchor()) {
      drafts = {format_date(*start, locale), ""};
    } else reset_fields();
    populate();
  }
}

void DatePicker::State::move(std::optional<CivilDate> day) {
  if (!day) return;
  hover.reset();
  cursor = std::clamp(*day, minimum, maximum);
  populate();
}

void DatePicker::State::invoke(dates_detail::Action action) {
  using dates_detail::Action;
  switch (action) {
    case Action::back_year: move(shift_months(cursor, -12)); return;
    case Action::back_month: move(shift_months(cursor, -1)); return;
    case Action::next_month: move(shift_months(cursor, 1)); return;
    case Action::next_year: move(shift_months(cursor, 12)); return;
    case Action::clear: selection.clear(); restore(); return;
    case Action::today:
    case Action::last_week: {
      const auto start = action == Action::last_week ? shift_days(today, -6) : std::optional{today};
      if (selection.apply({start.value_or(CivilDate{}), today})) {
        move(today);
        reset_fields();
      }
      return;
    }
  }
}

} // namespace cgpui

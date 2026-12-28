#include "cgpui/dates/picker.hpp"

#include <iostream>

int main() {
  using namespace cgpui;
  const CivilDate leap{2024, 2, 29};
  const DateRules rules{.disabled = {{2024, 3, 1}}};
  DateSelection range(DateMode::range, rules);
  if (!range.choose(leap) || range.value() || !range.choose({2024, 2, 28})) return 1;
  const DateRange expected{{2024, 2, 28}, leap};
  if (range.value() != expected || range.anchor()) return 2;
  if (!range.choose(leap) || range.choose({2024, 3, 2}) ||
      range.error() != DateError::crosses_disabled || range.anchor() != leap ||
      range.value() != expected) return 3;
  range.cancel();

  DatePicker picker({.today = leap, .mode = DateMode::range, .locale = DateLocale::chinese,
                     .rules = rules, .initial = range.value()});
  if (!picker.layout({{}, {360, 400}}) || !picker.day_rect(leap) ||
      !picker.field_rect(1) || parse_date(picker.draft(1), DateLocale::chinese) != leap) return 4;
  // An undersized pane must not leave stale hit targets behind.
  if (picker.layout({{}, {200, 400}}) || picker.day_rect(leap) ||
      picker.field_rect(1) || picker.value() != expected) return 5;
  std::cout << "sdk_dates_consumer: leap day, range rejection and picker layout verified\n";
  return 0;
}

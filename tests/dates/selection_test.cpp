#include "cgpui/dates/selection.hpp"

#include <iostream>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  const CivilDate start{2024, 2, 27}, eve{2024, 2, 28}, leap{2024, 2, 29};
  const CivilDate march{2024, 3, 1}, holiday{2024, 3, 2}, end{2024, 3, 3};
  const CivilDate invalid{2023, 2, 29};
  const DateRange day{start, start}, pair{start, eve}, span{start, end};
  DateRules rules{start, end, {holiday, leap, holiday}};

  const auto rejects = [](DateMode mode, DateRules bad) {
    try {
      DateSelection selection(mode, bad);
      return false;
    } catch (const std::invalid_argument&) {
      return true;
    }
  };
  CHECK(rejects(DateMode::range, {invalid, end, {}}));
  CHECK(rejects(DateMode::single, {start, {2024, 4, 31}, {}}));
  CHECK(rejects(DateMode::range, {end, start, {}}));
  CHECK(rejects(DateMode::single, {start, end, {leap, invalid}}));
  CHECK(rejects(static_cast<DateMode>(99), rules));
  CHECK(rejects(DateMode::range, {start, end, {}, static_cast<DisabledPolicy>(99)}));

  DateSelection single(DateMode::single, rules);
  CHECK(single.mode() == DateMode::single && !single.value() && !single.anchor());
  CHECK(single.enabled(start) && single.enabled(end) && !single.enabled(invalid));
  CHECK(!single.enabled(holiday) && !single.enabled(leap));
  CHECK(!single.enabled({2024, 2, 26}) && !single.enabled({2024, 3, 4}));
  CHECK(single.choose(start) && single.value() == day && !single.anchor());
  CHECK(!single.apply(pair) && single.error() == DateError::invalid);
  CHECK(!single.choose(invalid) && single.error() == DateError::invalid);
  CHECK(!single.choose({2024, 3, 4}) && single.error() == DateError::out_of_bounds);
  CHECK(!single.choose(leap) && single.error() == DateError::disabled);
  CHECK(single.value() == day && !single.anchor());
  CHECK(single.apply({end, end}) && single.error() == DateError::none);
  CHECK((single.value() == DateRange{end, end}));

  DateSelection range(DateMode::range, rules);
  CHECK(range.mode() == DateMode::range && range.error() == DateError::none);
  CHECK(!range.choose(leap) && !range.anchor() && !range.value());
  CHECK(range.choose(eve) && range.anchor() == eve && !range.value());
  CHECK(range.error() == DateError::none);
  CHECK(range.choose(start) && range.value() == pair && !range.anchor());
  CHECK(range.choose(start) && range.anchor() == start && range.value() == pair);
  CHECK(!range.choose(end) && range.error() == DateError::crosses_disabled);
  CHECK(range.enabled(end) && range.validate(pair) == DateError::none);
  CHECK(range.error() == DateError::crosses_disabled);
  CHECK(!range.choose(holiday) && range.error() == DateError::disabled);
  CHECK(!range.apply({eve, start}) && range.error() == DateError::reversed);
  CHECK(range.value() == pair && range.anchor() == start);
  CHECK(range.choose(start) && range.value() == day && !range.anchor());
  CHECK(range.error() == DateError::none);

  CHECK(range.choose(march) && !range.choose(invalid));
  range.cancel();
  CHECK(!range.anchor() && range.value() == day && range.error() == DateError::none);
  CHECK(range.choose(end) && range.apply(pair) && !range.anchor());
  CHECK(range.choose(end) && !range.choose(start));
  range.clear();
  CHECK(!range.anchor() && !range.value() && range.error() == DateError::none);

  rules.policy = DisabledPolicy::endpoints_only;
  DateSelection relaxed(DateMode::range, rules);
  CHECK(relaxed.choose(end) && relaxed.choose(start) && relaxed.value() == span);
  CHECK(relaxed.validate({leap, end}) == DateError::disabled);
  CHECK(relaxed.validate({start, holiday}) == DateError::disabled);
  CHECK(relaxed.validate({start, {2024, 3, 4}}) == DateError::out_of_bounds);
  CHECK(relaxed.validate({{2024, 2, 26}, end}) == DateError::out_of_bounds);
  CHECK(relaxed.validate({start, invalid}) == DateError::invalid);
  CHECK(range.validate(span) == DateError::crosses_disabled);

  DateSelection all(DateMode::range, {});
  CHECK(all.apply({{1, 1, 1}, {9999, 12, 31}}));
  DateSelection one(DateMode::range, {start, start, {}});
  CHECK(one.apply(day) && !one.enabled(eve));
  return 0;
}

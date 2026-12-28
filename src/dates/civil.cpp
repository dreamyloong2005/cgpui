#include "cgpui/dates/civil.hpp"

#include <algorithm>
#include <chrono>

namespace cgpui {
namespace {
namespace cal = std::chrono;

// Use only the calendar's day scale. No clock, zone conversion, or time
// of day participates, including when a region skips local midnight.
constexpr cal::local_days as_days(CivilDate date) {
  return cal::local_days{cal::year{date.year} / cal::month{date.month} / cal::day{date.day}};
}

} // namespace

unsigned days_in_month(int year, unsigned month) {
  if (year < 1 || year > 9999 || month < 1 || month > 12) return 0;
  return static_cast<unsigned>((cal::year{year} / cal::month{month} / cal::last).day());
}

bool valid_date(CivilDate date) {
  return date.day > 0 && date.day <= days_in_month(date.year, date.month);
}

unsigned weekday(CivilDate date) {
  if (!valid_date(date)) return 7;
  return cal::weekday{as_days(date)}.c_encoding();
}

std::optional<CivilDate> shift_days(CivilDate date, int delta) {
  if (!valid_date(date)) return {};
  const auto from = as_days(date);
  constexpr auto first = as_days({1, 1, 1});
  constexpr auto last = as_days({9999, 12, 31});
  // Check before adding: days::rep can be a 32-bit signed integer.
  if (delta < (first - from).count() || delta > (last - from).count()) return {};
  const cal::year_month_day next{from + cal::days{delta}};
  return CivilDate{static_cast<int>(next.year()), static_cast<unsigned>(next.month()),
                   static_cast<unsigned>(next.day())};
}

std::optional<CivilDate> shift_months(CivilDate date, int delta) {
  if (!valid_date(date)) return {};
  const int index = (date.year - 1) * 12 + static_cast<int>(date.month) - 1;
  if (delta < -index || delta >= 9999 * 12 - index) return {};
  const int year = (index + delta) / 12 + 1;
  const auto month = static_cast<unsigned>((index + delta) % 12 + 1);
  return CivilDate{year, month, std::min(date.day, days_in_month(year, month))};
}

} // namespace cgpui

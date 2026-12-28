#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace cgpui {

// A proleptic Gregorian calendar date, not an instant. Years 1 through
// 9999 are supported. The default value is invalid, never "today".
struct CivilDate {
  int year = 0;
  unsigned month = 0;
  unsigned day = 0;
  auto operator<=>(const CivilDate&) const = default;
};

enum class DateLocale { english, chinese };

[[nodiscard]] bool valid_date(CivilDate date);
// Zero for an invalid year or month.
[[nodiscard]] unsigned days_in_month(int year, unsigned month);
// Sunday = 0, Saturday = 6; invalid date = 7.
[[nodiscard]] unsigned weekday(CivilDate date);
[[nodiscard]] std::optional<CivilDate> shift_days(CivilDate date, int delta);
// Clamp to the last valid day of the destination month. Both shifts
// return nullopt for invalid input or a result outside the supported years.
[[nodiscard]] std::optional<CivilDate> shift_months(CivilDate date, int delta);

// Both locales accept YYYY-MM-DD; Chinese also accepts YYYY年M月D日
// with optional zero padding of month and day. Invalid dates format as "".
[[nodiscard]] std::string format_date(CivilDate date, DateLocale locale);
[[nodiscard]] std::optional<CivilDate> parse_date(std::string_view text, DateLocale locale);

} // namespace cgpui

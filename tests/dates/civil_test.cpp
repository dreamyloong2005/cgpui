#include "cgpui/dates/civil.hpp"

#include <array>
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using enum DateLocale;
  constexpr CivilDate first{1, 1, 1}, last{9999, 12, 31}, leap{2000, 2, 29};
  CHECK(valid_date(first) && valid_date(last) && valid_date(leap));
  CHECK(first < leap && leap < last);
  CHECK(days_in_month(1900, 2) == 28 && days_in_month(2000, 2) == 29);
  CHECK(days_in_month(0, 1) == 0 && days_in_month(10000, 1) == 0);
  CHECK(days_in_month(1, 0) == 0 && days_in_month(2024, 13) == 0);
  CHECK(weekday(first) == 1 && weekday({1970, 1, 1}) == 4 && weekday({2024, 3, 3}) == 0);
  const CivilDate invalid[] = {{}, {-1, 1, 1}, {0, 1, 1}, {10000, 1, 1}, {2024, 0, 1},
      {2024, 13, 1}, {2024, 4, 31}, {2024, 1, 0}, {1900, 2, 29}, {2000, 2, 30},
      {65537, 1, 1}, {2024, 257, 1}, {2024, 1, 257}};
  for (auto date : invalid) {
    CHECK(!valid_date(date) && weekday(date) == 7 && format_date(date, english).empty());
    CHECK(!shift_days(date, 0) && !shift_months(date, -1));
  }

  CHECK(!shift_days(first, -1) && !shift_days(last, 1));
  CHECK(!shift_months(first, -1) && !shift_months(last, 1));
  CHECK(shift_days(first, 3'652'058) == last && shift_days(last, -3'652'058) == first);
  for (int delta : {std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}) {
    CHECK(!shift_days(leap, delta) && !shift_months(leap, delta));
  }
  CHECK((shift_days({1999, 12, 31}, 1) == CivilDate{2000, 1, 1}));
  CHECK((shift_days({1900, 3, 1}, -1) == CivilDate{1900, 2, 28}));
  CHECK((shift_days({2000, 3, 1}, -1) == leap));
  CHECK((shift_months({2000, 1, 31}, 1) == leap));
  CHECK((shift_months({2000, 3, 31}, -1) == leap));
  CHECK((shift_months(leap, 12) == CivilDate{2001, 2, 28}));
  CHECK((shift_months({2024, 1, 31}, -13) == CivilDate{2022, 12, 31}));

  CHECK(format_date(first, english) == "0001-01-01");
  CHECK(format_date(leap, chinese) == "2000年2月29日");
  CHECK(parse_date("2000年02月29日", chinese) == leap);
  CHECK(parse_date("2000-02-29", chinese) == leap && !parse_date("2000年2月29日", english));
  for (auto locale : {english, chinese}) {
    for (auto date : {first, leap, last})
      CHECK(parse_date(format_date(date, locale), locale) == date);
    for (const auto* bad : {"", "0000-01-01", "1900-02-29", "2000-02-30", "2000-00-01",
                            "2000-2-29", "2000-01-1", "2000-10-021", " 2000-02-29", "2000-02-29 ",
                            "2000/02/29", "+2000-02-29", "10000-01-01", "2000年2月30日",
                            "2000年2月29", "2000年2月29日.", "2000年002月29日", "2000-2月29日"})
      CHECK(!parse_date(bad, locale));
    CHECK(!parse_date(std::string_view{"2000-02-29\0", 11}, locale));
  }

  // Walk a complete Gregorian cycle and compare to an independent calendar.
  constexpr std::array<unsigned, 12> lengths{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  CivilDate current = first;
  int elapsed = 0;
  for (int y = 1; y <= 400; ++y) {
    for (unsigned m = 1; m <= 12; ++m) {
      const bool longer = m == 2 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
      const auto count = lengths[m - 1] + longer;
      CHECK(days_in_month(y, m) == count);
      for (unsigned d = 1; d <= count; ++d) {
        CHECK((current == CivilDate{y, m, d}));
        CHECK(weekday(current) == static_cast<unsigned>((elapsed + 1) % 7));
        const auto next = shift_days(current, 1);
        CHECK(next && shift_days(*next, -1) == current);
        current = *next;
        ++elapsed;
      }
    }
  }
  CHECK((elapsed == 146097 && current == CivilDate{401, 1, 1}));
  return 0;
}

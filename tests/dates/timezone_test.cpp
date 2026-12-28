#include "cgpui/dates/picker.hpp"

#include <cstdlib>
#include <ctime>

// Change only this test process's C runtime. Confirm the same instant
// crosses a year boundary before checking the already-selected civil dates.
namespace {
int local_year(const char* zone) {
#ifdef _WIN32
  if (_putenv_s("TZ", zone) != 0) return 0;
  _tzset();
#else
  if (setenv("TZ", zone, 1) != 0) return 0;
  tzset();
#endif
  const std::time_t instant = 1704067200; // 2024-01-01T00:00:00Z
  const auto* civil = std::localtime(&instant);
  return civil ? civil->tm_year + 1900 : 0;
}
} // namespace

int main() {
  using namespace cgpui;
  if (local_year("PST8") != 2023) return 1;
  const DateRange range{{2023, 12, 31}, {2024, 1, 1}};
  DatePicker picker({.today = range.first, .mode = DateMode::range, .initial = range});
  if (picker.value() != range || picker.draft() != "2023-12-31") return 2;
  if (local_year("JST-9") != 2024) return 3;
  if (!picker.layout({{}, {350, 430}}) || picker.value() != range ||
      picker.draft() != "2023-12-31" || picker.draft(1) != "2024-01-01" ||
      picker.cursor() != range.first || !picker.day_rect(range.last)) return 4;
  if (parse_date(picker.draft(1), DateLocale::english) != range.last) return 5;
  return 0;
}

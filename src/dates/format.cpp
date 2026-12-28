#include "cgpui/dates/civil.hpp"

namespace cgpui {
namespace {

// Consume only ASCII digits in the prescribed width, and the exact
// separator. This keeps the grammar independent of the process locale.
unsigned field(std::string_view& text, unsigned min, unsigned max, std::string_view suffix) {
  unsigned value = 0;
  unsigned count = 0;
  while (count < max && !text.empty() && text.front() >= '0' && text.front() <= '9') {
    value = value * 10 + (text.front() - '0');
    ++count;
    text.remove_prefix(1);
  }
  if (count < min || !text.starts_with(suffix)) return 0;
  text.remove_prefix(suffix.size());
  return value;
}

} // namespace

std::string format_date(CivilDate date, DateLocale locale) {
  if (!valid_date(date)) return {};
  auto year = std::to_string(date.year);
  year.insert(0, 4 - year.size(), '0');
  const auto month = std::to_string(date.month);
  const auto day = std::to_string(date.day);
  if (locale == DateLocale::chinese) return year + "年" + month + "月" + day + "日";
  return year + (date.month < 10 ? "-0" : "-") + month + (date.day < 10 ? "-0" : "-") + day;
}

std::optional<CivilDate> parse_date(std::string_view text, DateLocale locale) {
  const bool chinese = locale == DateLocale::chinese && text.size() > 4 && text[4] != '-';
  const int year = static_cast<int>(field(text, 4, 4, chinese ? "年" : "-"));
  const auto month = field(text, chinese ? 1 : 2, 2, chinese ? "月" : "-");
  const auto day = field(text, chinese ? 1 : 2, 2, chinese ? "日" : "");
  const CivilDate date{year, month, day};
  if (!text.empty() || !valid_date(date)) return {};
  return date;
}

} // namespace cgpui

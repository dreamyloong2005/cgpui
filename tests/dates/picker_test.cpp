#include "cgpui/dates/picker.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  constexpr CivilDate leap{2024, 2, 29};
  const auto rejects = [](DatePickerOptions options) {
    try {
      DatePicker picker(options);
      return false;
    } catch (const std::invalid_argument&) {
      return true;
    }
  };
  CHECK(rejects({}));
  CHECK(rejects({.today = leap, .week_start = 7}));
  CHECK(rejects({.today = leap, .locale = static_cast<DateLocale>(2)}));
  CHECK(rejects({.today = leap, .rules = {.disabled = {leap}}, .initial = DateRange{leap, leap}}));
  DatePicker pivot({.today = leap, .rules = {.minimum = {2025, 1, 1}}});
  CHECK(!pivot.value() && pivot.cursor() == CivilDate{2025, 1, 1});
  const Rect box{{30, 32}, {350, 430}};
  for (unsigned start = 0; start < 7; ++start) {
    DatePicker picker({.today = leap, .week_start = start});
    CHECK(!picker.day_rect(leap) && picker.layout(box));
    CHECK(picker.field_rect() && !picker.field_rect(1));
    const auto monday = picker.day_rect({2024, 2, 26});
    const auto first = picker.day_rect({2024, 2, 1});
    CHECK(monday && first && first->origin.x == box.origin.x + 50 * ((4 + 7 - start) % 7));
    CHECK(monday->origin.x == box.origin.x + 50 * ((1 + 7 - start) % 7));
    CHECK(!picker.day_rect({2024, 2, 30}) && !picker.day_rect({2024, 3, 31}));
    CHECK(!picker.layout({{}, {299, 420}}) && !picker.day_rect(leap));
    CHECK(!picker.layout({{}, {320, std::numeric_limits<float>::infinity()}}));
    CHECK(!picker.field_rect());
  }
  for (auto date : {CivilDate{1, 1, 1}, CivilDate{9999, 12, 31}}) {
    DatePicker picker({.today = date, .mode = DateMode::range});
    CHECK(picker.layout(box) && picker.day_rect(date) && picker.field_rect(1));
    CHECK(!picker.value() && !picker.preview() && !picker.anchor());
  }
  return 0;
}

#include "cgpui/dates/selection.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cgpui {

DateSelection::DateSelection(DateMode mode, DateRules rules)
    : mode_(mode), rules_(std::move(rules)) {
  if (mode_ != DateMode::single && mode_ != DateMode::range) {
    throw std::invalid_argument("invalid date selection mode");
  }
  if (rules_.policy != DisabledPolicy::reject_crossing &&
      rules_.policy != DisabledPolicy::endpoints_only) {
    throw std::invalid_argument("invalid disabled date policy");
  }
  if (!valid_date(rules_.minimum) || !valid_date(rules_.maximum) ||
      rules_.maximum < rules_.minimum) {
    throw std::invalid_argument("invalid date selection bounds");
  }
  auto& dates = rules_.disabled;
  if (!std::all_of(dates.begin(), dates.end(), valid_date)) {
    throw std::invalid_argument("invalid disabled date");
  }
  std::sort(dates.begin(), dates.end());
  dates.erase(std::unique(dates.begin(), dates.end()), dates.end());
}

DateMode DateSelection::mode() const { return mode_; }
std::optional<DateRange> DateSelection::value() const { return value_; }
std::optional<CivilDate> DateSelection::anchor() const { return anchor_; }
DateError DateSelection::error() const { return error_; }

bool DateSelection::enabled(CivilDate date) const {
  return validate({date, date}) == DateError::none;
}

DateError DateSelection::validate(DateRange range) const {
  const auto [first, last] = range;
  if (!valid_date(first) || !valid_date(last)) return DateError::invalid;
  if (last < first) return DateError::reversed;
  if (mode_ == DateMode::single && first != last) return DateError::invalid;
  if (first < rules_.minimum || last > rules_.maximum) return DateError::out_of_bounds;

  const auto& dates = rules_.disabled;
  const auto next = std::lower_bound(dates.begin(), dates.end(), first);
  if (next == dates.end() || *next > last) return DateError::none;
  // A disabled endpoint takes precedence even if the interior also contains one.
  if (*next == first || std::binary_search(next, dates.end(), last)) return DateError::disabled;
  return rules_.policy == DisabledPolicy::reject_crossing ? DateError::crosses_disabled
                                                          : DateError::none;
}

bool DateSelection::choose(CivilDate date) {
  if (mode_ == DateMode::single) return apply({date, date});
  if (anchor_) {
    const auto [first, last] = std::minmax(*anchor_, date);
    return apply({first, last});
  }
  error_ = validate({date, date});
  if (error_ != DateError::none) return false;
  anchor_ = date;
  return true;
}

bool DateSelection::apply(DateRange range) {
  error_ = validate(range);
  if (error_ != DateError::none) return false;
  value_ = range;
  anchor_.reset();
  return true;
}

void DateSelection::clear() {
  cancel();
  value_.reset();
}

void DateSelection::cancel() {
  anchor_.reset();
  error_ = DateError::none;
}

} // namespace cgpui

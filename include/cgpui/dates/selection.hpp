#pragma once

#include "cgpui/dates/civil.hpp"

#include <optional>
#include <vector>

namespace cgpui {

struct DateRange {
  CivilDate first;
  CivilDate last;
  bool operator==(const DateRange&) const = default;
};

enum class DateMode { single, range };
enum class DisabledPolicy { reject_crossing, endpoints_only };

struct DateRules {
  CivilDate minimum{1, 1, 1};
  CivilDate maximum{9999, 12, 31};
  std::vector<CivilDate> disabled;
  DisabledPolicy policy = DisabledPolicy::reject_crossing;
};

enum class DateError { none, invalid, out_of_bounds, disabled, crosses_disabled, reversed };

class DateSelection {
 public:
  // Bounds are inclusive. Invalid dates or reversed bounds throw invalid_argument.
  DateSelection(DateMode mode, DateRules rules);
  [[nodiscard]] DateMode mode() const;
  // Checks a date on its own, independent of any pending range.
  [[nodiscard]] bool enabled(CivilDate date) const;
  [[nodiscard]] DateError validate(DateRange range) const;
  [[nodiscard]] std::optional<DateRange> value() const;
  [[nodiscard]] std::optional<CivilDate> anchor() const;
  [[nodiscard]] DateError error() const;

  // True means the click was accepted. In range mode the first click only
  // stages an anchor; the second commits both dates in chronological order.
  [[nodiscard]] bool choose(CivilDate date);
  // Unlike choose, explicit input must be ordered. Rejection preserves both
  // the committed value and any pending anchor.
  [[nodiscard]] bool apply(DateRange range);
  void clear();
  void cancel();

 private:
  DateMode mode_;
  DateRules rules_;
  std::optional<DateRange> value_;
  std::optional<CivilDate> anchor_;
  DateError error_ = DateError::none;
};

} // namespace cgpui

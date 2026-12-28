#include "period.hpp"

#include "../data_grid/ledger_source.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace lab::workbench {
namespace {

constexpr cgpui::CivilDate epoch{2024, 1, 1};
constexpr cgpui::RowId per_day = 8;

constexpr std::chrono::local_days as_days(cgpui::CivilDate date) {
  using namespace std::chrono;
  return local_days{year{date.year} / month{date.month} / day{date.day}};
}

cgpui::RowId records_before(cgpui::CivilDate date) {
  const auto days = as_days(date) - as_days(epoch);
  return static_cast<cgpui::RowId>(days.count()) * per_day;
}

} // namespace

cgpui::CivilDate posting_date(cgpui::RowId id) {
  if (!id) return {};
  const auto offset = (id - 1) / per_day;
  if (!std::in_range<int>(offset)) return {};
  return cgpui::shift_days(epoch, static_cast<int>(offset)).value_or(cgpui::CivilDate{});
}

std::string period_filter(std::optional<cgpui::DateRange> value) {
  using lab::grid::LedgerSource;
  if (!value) return {};
  const auto [first, last] = *value;
  if (!cgpui::valid_date(first) || !cgpui::valid_date(last) || first > last || last < epoch)
    return LedgerSource::interval(1, 0);
  return LedgerSource::interval(records_before(std::max(first, epoch)) + 1,
                                records_before(last) + per_day);
}

} // namespace lab::workbench

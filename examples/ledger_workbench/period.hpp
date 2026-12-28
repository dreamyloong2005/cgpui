#pragma once

#include "cgpui/data_grid/source.hpp"
#include "cgpui/dates/selection.hpp"

#include <optional>
#include <string>

namespace lab::workbench {

// Eight records per civil day, starting at ID 1 on 2024-01-01.
// ID zero and dates beyond year 9999 return an invalid CivilDate.
[[nodiscard]] cgpui::CivilDate posting_date(cgpui::RowId id);

// No selection means all rows. An invalid or reversed period selects none.
[[nodiscard]] std::string period_filter(std::optional<cgpui::DateRange> value);

} // namespace lab::workbench

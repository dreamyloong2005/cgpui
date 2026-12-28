#include "../../examples/ledger_workbench/period.hpp"
#include "../../examples/data_grid/ledger_source.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;

struct OwnedFile {
  fs::path path;
  ~OwnedFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::workbench;
  using lab::grid::LedgerSource;

  constexpr CivilDate before{2023, 12, 31}, start{2024, 1, 1}, next{2024, 1, 2};
  constexpr CivilDate feb{2024, 2, 28}, leap{2024, 2, 29}, march{2024, 3, 1};
  constexpr CivilDate after{2024, 3, 2}, last{9999, 12, 31};
  constexpr auto max_id = std::numeric_limits<RowId>::max();
  CHECK(!valid_date(posting_date(0)) && !valid_date(posting_date(max_id)));
  CHECK(!valid_date(posting_date(100'000'000)));
  CHECK(posting_date(1) == start && posting_date(8) == start && posting_date(9) == next);
  CHECK(posting_date(472) == feb && posting_date(473) == leap);
  CHECK(posting_date(480) == leap && posting_date(481) == march);
  CHECK(period_filter(std::nullopt).empty());
  CHECK(period_filter(DateRange{leap, leap}) == LedgerSource::interval(473, 480));
  CHECK(period_filter(DateRange{feb, march}) == LedgerSource::interval(465, 488));

  // A partial last day and an odd record count expose rounding in both filters.
  const auto path = fs::temp_directory_path() / ("cgpui-period-" +
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(lab::grid::Ledger::create(path, 481));
  OwnedFile cleanup{path};
  const LedgerSource source(path);
  struct Scenario {
    std::string filter;
    RowId first;
    RowId stride;
    std::size_t count;
  };
  const Scenario scenarios[]{
      {period_filter(std::nullopt), 1, 1, 481},
      {"even", 2, 2, 240},
      {LedgerSource::interval(0, 7), 1, 1, 7},
      {LedgerSource::interval(17, 17), 17, 1, 1},
      {LedgerSource::interval(450, max_id), 450, 1, 32},
      {LedgerSource::interval(0, 0), 0, 1, 0},
      {LedgerSource::interval(5, 4), 0, 1, 0},
      {LedgerSource::interval(max_id, max_id), 0, 1, 0},
      {LedgerSource::interval(1, max_id) + "0", 0, 1, 0},
      {LedgerSource::interval(1, 2) + "?", 0, 1, 0},
      {period_filter(DateRange{before, start}), 1, 1, 8},
      {period_filter(DateRange{next, leap}), 9, 1, 472},
      {period_filter(DateRange{march, last}), 481, 1, 1},
      {period_filter(DateRange{before, before}), 0, 1, 0},
      {period_filter(DateRange{after, last}), 0, 1, 0},
      {period_filter(DateRange{leap, start}), 0, 1, 0},
      {period_filter(DateRange{{2024, 2, 30}, march}), 0, 1, 0},
  };
  for (const auto& [filter, first, stride, count] : scenarios) {
    for (bool descending : {false, true}) {
      const GridQuery query{1, 1, descending, filter};
      CHECK(source.row_count(query) == count && !source.row_id(query, count));
      CHECK(!source.row_id(query, std::numeric_limits<std::size_t>::max()));
      CHECK(!source.row_index(query, 0) && !source.row_index(query, max_id));
      for (RowId id = 1; id <= 482; ++id) {
        const auto index = source.row_index(query, id);
        if (id < first || id >= first + stride * count || (id - first) % stride) {
          CHECK(!index);
          continue;
        }
        const auto offset = (id - first) / stride;
        CHECK(index == (descending ? count - 1 - offset : offset));
        CHECK(source.row_id(query, *index) == id);
      }
    }
  }
  return 0;
}

#include "ledger_source.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace lab::grid {
using namespace cgpui;
namespace {

constexpr std::string_view prefix = "ids:";

struct Rows {
  RowId first;
  RowId stride;
  std::size_t count;
};

Rows matching_rows(std::string_view filter, std::size_t count) {
  if (filter == "even") return {2, 2, count / 2};
  if (!filter.starts_with(prefix)) return {1, 1, count};
  filter.remove_prefix(prefix.size());
  const auto end = filter.data() + filter.size();
  RowId first{}, last{};
  const auto left = std::from_chars(filter.data(), end, first);
  if (left.ec != std::errc{} || left.ptr == end || *left.ptr != ':') return {};
  const auto right = std::from_chars(left.ptr + 1, end, last);
  if (right.ec != std::errc{} || right.ptr != end) return {};
  first = std::max<RowId>(1, first);
  last = std::min<RowId>(count, last);
  if (first > last) return {};
  return {first, 1, static_cast<std::size_t>(last - first + 1)};
}

} // namespace

LedgerSource::LedgerSource(const std::filesystem::path& path)
    : file(std::make_shared<Ledger>(path)), edits(std::make_shared<GridEdits>(file->columns())) {}

std::string LedgerSource::interval(RowId first, RowId last) {
  return std::string(prefix) + std::to_string(first) + ":" + std::to_string(last);
}

std::vector<GridColumn> LedgerSource::columns() const { return file->columns(); }

std::size_t LedgerSource::row_count(const GridQuery& q) const {
  return matching_rows(q.filter, file->count()).count;
}

RowId LedgerSource::row_id(const GridQuery& q, std::size_t index) const {
  const auto rows = matching_rows(q.filter, file->count());
  if (index >= rows.count) return 0;
  const auto offset = q.descending ? rows.count - 1 - index : index;
  return rows.first + offset * rows.stride;
}

std::optional<std::size_t> LedgerSource::row_index(const GridQuery& q, RowId id) const {
  const auto rows = matching_rows(q.filter, file->count());
  if (!rows.count || id < rows.first || (id - rows.first) % rows.stride) return {};
  const auto offset = (id - rows.first) / rows.stride;
  if (offset >= rows.count) return {};
  const auto index = static_cast<std::size_t>(offset);
  return q.descending ? rows.count - 1 - index : index;
}

std::optional<GridValue> LedgerSource::loaded(GridKey key) const {
  const auto original = pages.lookup(key);
  if (!original) return {};
  return edits->value(key, *original);
}

GridBatch LedgerSource::read(const GridRequest& view) {
  auto result = pages.read(view, *this);
  if (result.cells.empty()) return result;
  std::size_t i = 0;
  for (auto row : view.rows) {
    for (auto col : view.columns) {
      if (auto value = loaded({row, col})) result.cells[i] = std::move(value->text);
      ++i;
    }
  }
  return result;
}

} // namespace lab::grid

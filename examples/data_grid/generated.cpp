#include "generated.hpp"

#include <stdexcept>

namespace lab::grid {
using namespace cgpui;
namespace {

// Each metric is a cyclic permutation of row numbers. Even shifts make
// sorting an even-ID filter invertible too, without building a row array.
std::size_t shift(ColumnId column, std::size_t rows) {
  return column < 2 ? 0 : ((column - 1) * 7918) % rows;
}

} // namespace

Generated::Generated(std::size_t rows) : count_(rows) {
  if (!rows || rows % 2 || rows > 1'000'000'000)
    throw std::invalid_argument("Expected an even positive row count up to one billion");
}

std::vector<GridColumn> Generated::columns() const {
  std::vector<GridColumn> columns{{1, "Record ID", 144}};
  for (ColumnId i = 2; i <= 1000; ++i)
    columns.push_back({i, "Metric " + std::to_string(i - 1), 120});
  return columns;
}

std::size_t Generated::row_count(const GridQuery& query) const {
  return query.filter == "even" ? count_ / 2 : count_;
}

RowId Generated::row_id(const GridQuery& query, std::size_t index) const {
  const auto n = row_count(query);
  if (index >= n) return 0;
  if (query.descending) index = n - 1 - index;
  const auto stride = count_ / n;
  return ((index * stride + stride - 1 + count_ - shift(query.sort_by, count_)) % count_) + 1;
}

std::optional<std::size_t> Generated::row_index(const GridQuery& query, RowId id) const {
  const auto n = row_count(query);
  const auto stride = count_ / n;
  if (!id || id > count_ || id % stride) return {};
  const auto index = ((id - 1 + shift(query.sort_by, count_)) % count_) / stride;
  return query.descending ? n - 1 - index : index;
}

GridBatch Generated::read(const GridRequest& request) {
  GridBatch result{request.query.version, {}};
  result.cells.reserve(request.rows.size() * request.columns.size());
  for (const auto row : request.rows) {
    if (request.stop.stop_requested()) break;
    for (const auto col : request.columns) {
      ++reads;
      if (col == 1) result.cells.push_back("REC-" + std::to_string(row));
      else result.cells.push_back(std::to_string((row - 1 + shift(col, count_)) % count_ + 1));
    }
  }
  return result;
}

} // namespace lab::grid

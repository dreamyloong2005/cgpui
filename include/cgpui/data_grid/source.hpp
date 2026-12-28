#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

namespace cgpui {

// Nonzero, stable domain keys. Display indices are zero based.
using RowId = std::uint64_t;
using ColumnId = std::uint64_t;

struct GridKey {
  RowId row;
  ColumnId column;
  auto operator<=>(const GridKey&) const = default;
};

struct GridColumn {
  ColumnId id;
  std::string label;
  double width = 128;
  bool read_only = false;
  bool sortable = true;
};

struct GridQuery {
  std::uint64_t version = 0;
  ColumnId sort_by = 0;
  bool descending = false;
  std::string filter;
  bool operator==(const GridQuery&) const = default;
};

// One compact block in display order. A block can contain only the newly
// visible rows or columns; do not assume the keys form consecutive ranges.
// References and spans are borrowed only for the synchronous read.
struct GridRequest {
  const GridQuery& query;
  std::span<const RowId> rows;
  std::span<const ColumnId> columns;
  std::stop_token stop;
};

struct GridBatch {
  std::uint64_t version;
  std::vector<std::string> cells; // row major
};

class GridDataSource {
 public:
  virtual ~GridDataSource() = default;
  virtual std::vector<GridColumn> columns() const = 0;
  virtual std::size_t row_count(const GridQuery&) const = 0;
  virtual RowId row_id(const GridQuery&, std::size_t index) const = 0;
  virtual std::optional<std::size_t> row_index(const GridQuery&, RowId id) const = 0;
  virtual GridBatch read(const GridRequest&) = 0;
};

} // namespace cgpui

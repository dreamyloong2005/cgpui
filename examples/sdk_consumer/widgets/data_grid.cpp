#include "cgpui/data_grid/grid.hpp"

#include <iostream>
#include <string>

namespace {
using namespace cgpui;

class Records final : public GridDataSource {
 public:
  static constexpr std::size_t count = 1'000'000;
  bool stale = false;

  std::vector<GridColumn> columns() const override { return {{7, "Record"}}; }
  std::size_t row_count(const GridQuery&) const override { return count; }
  RowId row_id(const GridQuery& q, std::size_t index) const override {
    return q.descending ? count - index : index + 1;
  }
  std::optional<std::size_t> row_index(const GridQuery& q, RowId id) const override {
    if (!id || id > count) return {};
    return q.descending ? count - id : id - 1;
  }
  GridBatch read(const GridRequest& request) override {
    GridBatch batch{stale ? 0 : request.query.version, {}};
    for (const auto row : request.rows) batch.cells.push_back(std::to_string(row));
    return batch;
  }
};
} // namespace

int main() {
  Records source;
  DataGrid grid(source, {.reuse_overlap = true});
  const Rect bounds{{}, {300, 184}};
  if (!grid.layout(bounds) || grid.metrics().resident_cells != 5) return 1;
  grid.scroll_to(0, 30);
  if (!grid.layout(bounds) || grid.metrics().requested_cells != 6 ||
      grid.cell_text({5, 0}) != "6") return 2;
  if (!grid.select({Records::count - 1, 0}) || grid.select({Records::count, 0})) return 3;

  // Sort by stable ID and deliberately return a stale result on the first read.
  grid.set_query({.version = 1, .sort_by = 7, .descending = true});
  source.stale = true;
  if (grid.layout(bounds) || grid.cell_text({0, 0}) || grid.metrics().resident_cells) return 4;
  source.stale = false;
  if (!grid.layout(bounds) || grid.cell_text({0, 0}) != "1000000" ||
      !grid.active() || grid.active()->row != 0 || !grid.selection() ||
      grid.selection()->active != GridKey{Records::count, 7}) return 5;
  std::cout << "sdk_data_grid_consumer: partial reads, stale results and stable selection verified\n";
  return 0;
}

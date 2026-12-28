#include "../../examples/data_grid/generated.hpp"
#include "cgpui/data_grid/grid.hpp"

#include <iostream>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct Source final : lab::grid::Generated {
  enum Mode { normal, duplicate_row, duplicate_col, stale, truncated, cancelled, empty } mode = normal;
  std::stop_source cancellation;
  DataGrid* replace_query = nullptr;
  std::vector<GridColumn> columns() const override {
    if (mode == duplicate_col) return {{1, "a"}, {1, "b"}};
    return {{1, "a"}, {2, "b"}};
  }
  std::size_t row_count(const GridQuery& q) const override {
    return mode == empty ? 0 : Generated::row_count(q);
  }
  RowId row_id(const GridQuery& q, std::size_t row) const override {
    return mode == duplicate_row ? 1 : Generated::row_id(q, row);
  }
  GridBatch read(const GridRequest& request) override {
    auto result = Generated::read(request);
    if (mode == stale) ++result.version;
    if (mode == truncated) result.cells.pop_back();
    if (mode == cancelled) cancellation.request_stop();
    if (replace_query) {
      auto* target = replace_query;
      replace_query = nullptr;
      target->set_query({.version = request.query.version, .filter = "even"});
    }
    return result;
  }
};
} // namespace

int main() {
  constexpr Rect rect{{}, {400, 334}};
  Source source;
  source.mode = Source::duplicate_col;
  try {
    DataGrid invalid(source);
    return 1;
  } catch (const std::invalid_argument&) {}
  source.mode = Source::normal;
  DataGrid limited(source, {.max_cells = 19});
  CHECK(!limited.layout(rect) && source.reads == 0);
  DataGrid grid(source, {.reuse_overlap = true});
  CHECK(grid.layout(rect) && grid.metrics().resident_cells == 20);
  for (auto mode : {Source::stale, Source::duplicate_row, Source::truncated, Source::cancelled}) {
    source.mode = mode;
    grid.set_query({.version = 3});
    CHECK(!grid.layout(rect, source.cancellation.get_token()));
    CHECK(!grid.metrics().resident_cells && !grid.hit_test({100, 100}) && !grid.cell_text({0, 0}));
  }
  source.mode = Source::normal;
  const auto before = source.reads;
  CHECK(!grid.layout(rect, source.cancellation.get_token()) && source.reads == before);
  CHECK(grid.layout(rect) && grid.select({0, 0}));
  source.replace_query = &grid;
  grid.scroll_to(0, 30);
  CHECK(!grid.layout(rect) && !grid.metrics().resident_cells && grid.query().filter == "even");
  grid.scroll_to(0, 0);
  CHECK(!grid.active() && !grid.selection() && grid.layout(rect));
  CHECK(grid.cell_text({0, 0}) == "REC-2");
  source.mode = Source::empty;
  grid.set_query({.version = 5});
  CHECK(grid.layout(rect) && !grid.metrics().resident_cells && !grid.select({0, 0}));
  return 0;
}

#include "../../examples/data_grid/generated.hpp"
#include "cgpui/data_grid/grid.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  constexpr Rect bounds{{12, 16}, {580, 334}};
  constexpr DataGridOptions options{.frozen_rows = 1, .frozen_columns = 1};
  lab::grid::Generated million;
  lab::grid::Generated small(1000);
  DataGrid grid(million, options), other(small, options);
  CHECK(grid.layout(bounds) && other.layout(bounds));
  const auto initial = grid.metrics();
  CHECK(initial.visible_rows == 10 && initial.visible_columns == 4);
  CHECK(initial.resident_cells == 40 && initial.requests == 1 && million.reads == 40);
  CHECK(other.metrics().resident_cells == initial.resident_cells && small.reads == million.reads);
  CHECK(grid.cell_text({0, 0}) == "REC-1");
  CHECK(grid.layout(bounds) && million.reads == 40);
  CHECK(grid.select({0, 0}) && grid.select({999999, 999}, true));
  CHECK(grid.selected({250000, 400}) && grid.layout(bounds));
  const auto last = grid.cell_rect({999999, 999});
  CHECK(last && last->origin.x + last->size.width == 592 && last->origin.y + last->size.height == 350);
  CHECK(grid.hit_test({591, 349})->column == 999 && grid.hit_test({591, 349})->row == 999999);
  CHECK(!grid.hit_test({592, 349}) && !grid.cell_rect({1, 1}));
  CHECK(grid.cell_text({999999, 0}) == "REC-1000000" && grid.cell_text({0, 0}) == "REC-1");
  CHECK(grid.metrics().resident_cells == 40 && million.reads == 80);
  grid.scroll_to(120.25, 1'234'567.25);
  CHECK(grid.layout(bounds));
  const auto pivot = *grid.hit_test({232, 80});
  CHECK(pivot.row == 41153 && pivot.column == 2);
  CHECK(grid.hit_test({231, 79})->row == 0 && grid.hit_test({231, 79})->column == 0);
  const auto next = *grid.cell_rect({pivot.row + 1, pivot.column + 1});
  CHECK(grid.resize_row(10, 64.75) && grid.resize_column(1, 89.25));
  CHECK(grid.layout(bounds));
  const auto after = *grid.cell_rect({pivot.row + 1, pivot.column + 1});
  CHECK(after.origin.x == next.origin.x && after.origin.y == next.origin.y);
  CHECK(grid.resize_row(999999, 48) && grid.resize_column(999, 90));
  CHECK(grid.move_column(999, 2) && grid.active()->column == 2);
  CHECK(grid.selection()->active.column == 1000 && grid.selection()->active.row == 1'000'000);
  grid.set_query({.version = 12, .sort_by = 1, .descending = true});
  CHECK(grid.layout(bounds) && grid.active()->row == 0 && grid.cell_rect({0, 2})->size.height == 48);
  CHECK(grid.cell_rect({0, 2})->size.width == 90 && grid.cell_text({0, 0}) == "REC-1000000");
  grid.set_query({.version = 13, .sort_by = 9, .filter = "even"});
  CHECK(grid.layout(bounds) && grid.row_count() == 500'000 && grid.selection()->active.row == 1'000'000);
  CHECK(grid.selection()->anchor.row == 1'000'000 && grid.cell_rect(*grid.active()));
  CHECK(grid.select({1, 1}) && !grid.select({grid.row_count(), 0}));
  CHECK(!grid.resize_row(0, 0) && !grid.resize_column(0, 1) && !grid.move_column(0, 1000));
  grid.freeze(500'000, 1000);
  CHECK(grid.layout(bounds) && grid.metrics().resident_cells <= 50);
  CHECK(grid.layout({{}, {30, 20}}) && !grid.metrics().resident_cells);
  return 0;
}

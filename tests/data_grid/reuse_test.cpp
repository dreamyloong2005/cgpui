#include "../../examples/data_grid/generated.hpp"
#include "cgpui/data_grid/grid.hpp"

#include <iostream>
#include <random>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  lab::grid::Generated data;
  DataGrid grid(data, {.frozen_rows = 1, .frozen_columns = 1, .reuse_overlap = true});
  const Rect frame{{}, {580, 334}};
  CHECK(grid.layout(frame) && data.reads == 40);
  grid.scroll_to(0, 90);
  CHECK(grid.layout(frame) && data.reads == 52);
  CHECK(grid.cell_text({0, 0}) == "REC-1" && grid.cell_text({4, 0}) == "REC-5");
  CHECK(grid.cell_text({12, 0}) == "REC-13" && !grid.cell_text({3, 0}));
  grid.scroll_to(0, 30);
  CHECK(grid.layout(frame) && data.reads == 60 && grid.cell_text({2, 0}) == "REC-3");
  grid.scroll_to(120, 30);
  CHECK(grid.layout(frame) && data.reads == 70);
  const auto retained = std::string(*grid.cell_text({2, 2}));
  const auto added = std::string(*grid.cell_text({2, 4}));
  CHECK(!grid.cell_text({2, 1}) && added == "31675" && retained == "15839");
  CHECK(grid.move_column(2, 4) && grid.layout(frame));
  CHECK(data.reads == 70 && grid.cell_text({2, 4}) == retained && grid.cell_text({2, 3}) == added);
  grid.set_query({.version = 42});
  CHECK(grid.layout(frame) && data.reads == 110);
  CHECK(grid.layout({{}, {580, 214}}) && data.reads == 110 && grid.metrics().resident_cells == 24);
  CHECK(grid.layout(frame) && data.reads == 126);
  lab::grid::Generated reference;
  DataGrid full(reference, {.frozen_rows = 1, .frozen_columns = 1});
  CHECK(full.move_column(2, 4));
  full.set_query({.version = 42});
  std::mt19937 random(729);
  for (int turn = 0; turn < 240; ++turn) {
    const auto before = grid.metrics();
    const double x = turn % 2 ? random() % 1500 : before.scroll_x;
    const double y = turn % 2 ? before.scroll_y : random() % 2400;
    grid.scroll_to(x, y);
    full.scroll_to(x, y);
    CHECK(grid.layout(frame) && full.layout(frame));
    for (float py = 35; py < 334; py += 13) {
      for (float px = 77; px < 580; px += 41) {
        const auto position = grid.hit_test({px, py});
        CHECK(position && grid.cell_text(*position) == full.cell_text(*position));
      }
    }
  }
  CHECK(reference.reads > data.reads);
  return 0;
}

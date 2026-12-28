#include "../../examples/data_grid/generated.hpp"
#include "cgpui/data_grid/grid.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  lab::grid::Generated source;
  const Rect viewport{{}, {580, 334}};
  DataGrid grid(source, {.reuse_overlap = true});
  CHECK(grid.layout(viewport));
  const auto first = source.reads;
  const GridKey key{2, 3};
  CHECK(grid.key_at({1, 2}) == key && grid.editable(key));
  CHECK(!grid.key_at({0, 1000}) && !grid.position_of({0, 3}) && !grid.editable({1, 0}));
  CHECK(!grid.patch({999, 2}, "not loaded") && !grid.patch({1, 999}, "not loaded"));
  CHECK(grid.select({1, 2}) && grid.move_column(2, 1) && grid.patch(key, "local"));
  CHECK(grid.layout(viewport) && grid.cell_text({1, 1}) == "local" && source.reads == first);
  grid.scroll_to(0, 37);
  CHECK(grid.layout(viewport) && grid.cell_text({1, 1}) == "local");
  const auto rect = grid.cell_rect({1, 1});
  CHECK(rect && rect->size.height == 23);
  std::size_t count = 0;
  bool matched = false;
  grid.set_cell_painter([&](PaintList& list, const GridCell& cell, const WorkbenchTheme& t) {
    ++count;
    if (cell.key != key) return false;
    matched = cell.selected && !cell.read_only && cell.text == "local" &&
        cell.bounds.origin.y == rect->origin.y - 7 && cell.bounds.size.height == 30;
    list.fill_text(cell.bounds, t.text, "custom");
    return true;
  });
  PaintList list;
  grid.paint(list, {});
  CHECK(matched && count == grid.metrics().resident_cells);
  bool clipped = false;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text) continue;
    CHECK(cmd.text.content != "local");
    if (cmd.text.content == "custom")
      clipped = cmd.clip_rect && cmd.clip_rect->origin.y == rect->origin.y &&
          cmd.clip_rect->size.height == rect->size.height;
  }
  CHECK(clipped);
  const auto before = source.reads;
  grid.invalidate_visible();
  CHECK(!grid.cell_text({1, 1}) && !grid.patch(key, "late"));
  CHECK(grid.layout(viewport) && grid.cell_text({1, 1}) != "local");
  CHECK(source.reads == before + grid.metrics().resident_cells);
  return 0;
}

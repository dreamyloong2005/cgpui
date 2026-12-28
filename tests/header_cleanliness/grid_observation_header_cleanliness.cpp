#include "cgpui/ui/observation/grid.hpp"

int main() {
  cgpui::GridSample grid;
  grid.columns.tracks.emplace_back();
  return grid.columns.tracks.front().collapsed || grid.rows.inherited || !grid.rows.names.empty();
}

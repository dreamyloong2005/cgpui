#include "cgpui/ui/element_grid.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void automatic_repetitions() {
  const auto t = parse_grid_template(
      "display:inline-grid;grid-template-columns:repeat(auto-fill, 50px)").value();
  Style style;
  style.min_size.height = 60;
  GridElement grid(t, {.base=style});
  grid.set_grid_placement(parse_grid_placement("aspect-ratio:1/1").value());
  const auto first = grid.layout_grid({});
  if (first.columns.sizes.size() != 2 || first.box.size.width != 100 || first.box.size.height != 100)
    throw std::runtime_error("minimum did not grow automatic repetitions before ratio transfer");
  grid.set_grid_placement(parse_grid_placement("aspect-ratio:2/1").value());
  const auto next = grid.layout_grid({});
  if (next.columns.sizes.size() != 3 || next.box.size.width != 150 || next.box.size.height != 75)
    throw std::runtime_error("ratio reused stale transferred sizes");
  grid.set_grid_placement(parse_grid_placement("aspect-ratio:1/0").value());
  const auto plain = grid.layout_grid({});
  if (plain.columns.sizes.size() != 1 || plain.box.size.width != 50 || plain.box.size.height != 60)
    throw std::runtime_error("degenerate ratio transferred an axis");
}

void decorated_grid() {
  Style style;
  style.preferred_size.width = 100;
  style.padding.top = style.padding.bottom = 20;
  style.border_width.top = style.border_width.bottom = 10;
  GridElement grid(GridTemplate::css(), {.base=style});
  grid.set_grid_placement(parse_grid_placement("aspect-ratio:5/2").value());
  grid.children().push_back(std::make_unique<StyledElement>(Style{}));
  const auto box = grid.layout_grid({});
  if (box.rows.sizes.size() != 1 || box.rows.sizes.front() != 40 ||
      box.box.size.height != 100 || box.content.origin.y != 30 ||
      grid.children().front()->layout_bounds()->size.height != 40)
    throw std::runtime_error("decorations affected row free space");
  style.preferred_size.height = 10;
  GridElement fixed(GridTemplate::css(), {.base=style});
  fixed.set_grid_placement(grid.grid_placement());
  if (fixed.layout({}).size.height != 70)
    throw std::runtime_error("ratio overrode a definite height");
}

void limits_and_vertical() {
  const auto t = parse_grid_template(
      "display:inline-grid;grid-template-columns:repeat(auto-fill, 50px)").value();
  Style style;
  style.max_size.height = 90;
  GridElement grid(t, {.base=style});
  grid.set_grid_placement(parse_grid_placement("aspect-ratio:2/1").value());
  const auto box = grid.layout_grid({});
  if (box.columns.sizes.size() != 3 || box.box.size.width != 150 || box.box.size.height != 75)
    throw std::runtime_error("maximum did not floor the repetition count");
  auto vertical = t;
  vertical.writing_mode = GridWritingMode::vertical_rl;
  Style minimum;
  minimum.min_size.width = 120;
  GridElement rotated(vertical, {.base=minimum});
  rotated.set_grid_placement(grid.grid_placement());
  const auto result = rotated.layout_grid({});
  if (result.columns.sizes.size() != 2 || result.box.size.width != 200 || result.box.size.height != 100)
    throw std::runtime_error("vertical inline sizing inverted the physical aspect ratio");
}
} // namespace

int main() {
  try {
    automatic_repetitions();
    decorated_grid();
    limits_and_vertical();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

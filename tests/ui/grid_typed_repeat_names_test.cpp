#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using T = GridTrack;

void round_trip(const GridTemplate& grid, std::string_view columns, std::string_view rows) {
  const auto css = serialize_grid_css(grid);
  const auto parsed = parse_grid_template(css).value();
  for (auto& value : {grid, parsed}) {
    const auto layout = GridElement(value).layout_grid({});
    if (layout.columns.resolved_css() != columns || layout.rows.resolved_css() != rows)
      throw std::runtime_error("wrong expanded line names: " + layout.columns.resolved_css() +
                               " / " + layout.rows.resolved_css() + " from " + css);
  }
}

void compact() {
  auto grid = GridTemplate::css();
  grid.columns = {T::repeat(2, T::px(10)), T::px(20)};
  grid.column_names = {{}, {"mid"}, {"end"}, {"tail"}};
  grid.rows = {T::repeat(2, T::px(5))};
  grid.row_names = {{}, {}, {"last"}};
  round_trip(grid, "10px [mid] 10px [end] 20px [tail]", "5px 5px [last]");
  const auto css = serialize_grid_css(grid);
  if (grid_css_value(css, "grid-template-rows") != "repeat(2, 5px) [last]")
    throw std::runtime_error("a trailing name need not split a repeat");
}

void pattern() {
  auto grid = GridTemplate::css();
  grid.columns = {T::px(20)};
  grid.column_repeats = {{.tracks = {T::px(10), T::px(5)}, .names = {{"s"}, {"m"}, {"e"}},
                          .count = 2, .before_names = {"x"}, .after_names = {"y"}}};
  grid.column_names = {{"first"}, {}, {"joint"}, {"inner"}, {"end"}, {"last"}};
  round_trip(grid, "[first x s] 10px [m] 5px [joint e s] 10px [inner m] 5px [end e y] 20px [last]", "none");
}

void insertion_order() {
  auto grid = GridTemplate::css();
  grid.rows = {T::px(3)};
  grid.row_repeats = {
      {.before = 1, .tracks = {T::px(4)}, .count = 2},
      {.before = 0, .tracks = {T::px(1)}, .after_names = {"a"}},
      {.before = 0, .tracks = {T::px(2)}, .before_names = {"b"}}};
  grid.row_names = {{}, {"start"}, {}, {}, {"second"}};
  round_trip(grid, "none", "1px [start a b] 2px 3px 4px [second] 4px");
}

void large() {
  auto grid = GridTemplate::css();
  grid.rows = {T::repeat(2147483647, T::px(1))};
  grid.row_names = {{}, {"here"}};
  const auto css = serialize_grid_css(grid);
  if (grid_css_value(css, "grid-template-rows") != "1px [here] repeat(2147483646, 1px)")
    throw std::runtime_error("untouched runs should stay compact: " + css);
}
} // namespace

int main() {
  try {
    compact();
    pattern();
    insertion_order();
    large();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

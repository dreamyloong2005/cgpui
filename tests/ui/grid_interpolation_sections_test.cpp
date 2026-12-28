#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using T = GridTrack;

void check(std::string_view actual, std::string_view expected) {
  if (actual != expected)
    throw std::runtime_error("expected " + std::string(expected) + ", got " + std::string(actual));
}

void columns(const GridTemplate& grid, std::string_view expected) {
  check(grid_css_value(serialize_grid_css(grid), "grid-template-columns", {}, true).value(), expected);
}

void compact_repeat() {
  auto a = GridTemplate::css();
  a.columns = {T::px(4), T::repeat(2, T::px(10)), T::px(20)};
  const auto b = parse_grid_template("grid-template-columns:12px repeat(2, [x] 30px) 40px [e]").value();
  columns(interpolate_grid(a, b, .25F), "6px repeat(2, 15px) 25px");
  columns(interpolate_grid(b, a, .75F), "6px repeat(2, 15px) 25px");
  columns(interpolate_grid(a, b, .75F), "10px repeat(2, [x] 25px) 35px [e]");
  columns(add_grid(a, b), "16px repeat(2, [x] 40px) 60px [e]");
  columns(add_grid(b, a), "16px repeat(2, 40px) 60px");
  const auto mid = interpolate_grid(a, b, .5F);
  columns(mid, "8px repeat(2, [x] 20px) 30px [e]");
  auto box = grid().grid_template(mid).size(200, 100).build();
  check(grid_test::grid_node(box).layout_grid({}).columns.resolved_css(),
        "8px [x] 20px [x] 20px 30px [e]");
}

void inserted_pattern() {
  auto a = GridTemplate::css();
  a.rows = {T::px(4), T::fr(2)};
  a.row_repeats = {{.before = 1, .tracks = {T::minmax(T::px(2), T::fr()), T::px(10)}, .count = 3}};
  const auto b = parse_grid_template("grid-template-rows:8px repeat(3, minmax(8px,3fr) 30px) 4fr").value();
  for (auto mid : {interpolate_grid(a, b, .5F), interpolate_grid(b, a, .5F)}) {
    check(grid_css_value(serialize_grid_css(mid), "grid-template-rows", {}, true).value(),
          "6px repeat(3, minmax(5px, 2fr) 20px) 3fr");
  }
}

void computed_shape() {
  // A one-track suffix and an explicit repeat(1, ...) have the same used
  // track count but different computed list structure (Grid §7.2.5).
  const auto a = parse_grid_template("grid-template-columns:repeat(2, 10px) 20px").value();
  const auto b = parse_grid_template("grid-template-columns:repeat(2, 30px) repeat(1, 40px)").value();
  columns(interpolate_grid(a, b, .25F), "repeat(2, 10px) 20px");
  columns(interpolate_grid(a, b, .5F), "repeat(2, 30px) repeat(1, 40px)");
  columns(add_grid(a, b), "repeat(2, 30px) repeat(1, 40px)");
  auto huge = GridTemplate::css();
  huge.columns = {T::repeat(2147483647, T::px(10))};
  const auto to = parse_grid_template("grid-template-columns:repeat(2147483647, 30px)").value();
  columns(interpolate_grid(huge, to, .5F), "repeat(2147483647, 20px)");
}

void deferred_calculation() {
  auto a = GridTemplate::css();
  a.columns = {T::repeat(2, T::px(10))};
  const auto b = parse_grid_template("grid-template-columns:repeat(2, min(50%, 100px))").value();
  const auto mid = interpolate_grid(a, b, .5F);
  auto small = grid().grid_template(mid).size(100, 100).build();
  auto large = grid().grid_template(mid).size(300, 100).build();
  check(grid_test::grid_node(small).layout_grid({}).columns.resolved_css(), "30px 30px");
  check(grid_test::grid_node(large).layout_grid({}).columns.resolved_css(), "55px 55px");
}
} // namespace

int main() {
  try {
    compact_repeat();
    inserted_pattern();
    computed_shape();
    deferred_calculation();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(std::string_view actual, std::string_view expected) {
  if (actual != expected)
    throw std::runtime_error("expected " + std::string(expected) + ", got " + std::string(actual));
}

void patterns() {
  // Grid 1/2 §7.6: equal-length patterns combine by computed type per
  // item. One incompatible size must not make its siblings discrete.
  for (const std::string prop : {"grid-auto-rows", "grid-auto-columns"}) {
    const auto from = parse_grid_template(prop + ":10px minmax(4px, 1fr) auto fit-content(40px)").value();
    const auto to = parse_grid_template(prop + ":30px minmax(12px, 3fr) 30px fit-content(80px)").value();
    const auto value = [&](const GridTemplate& grid) {
      return grid_css_value(serialize_grid_css(grid), prop, {}, true).value();
    };
    check(value(interpolate_grid(from, to, .25F)), "15px minmax(6px, 1.5fr) auto fit-content(50px)");
    check(value(interpolate_grid(from, to, .5F)), "20px minmax(8px, 2fr) 30px fit-content(60px)");
    check(value(interpolate_grid(from, to, -1)), "0px minmax(0px, 0fr) auto fit-content(0px)");
    check(value(add_grid(from, to)), "40px minmax(16px, 4fr) 30px fit-content(120px)");

    // Initial 'auto' and a length are still incompatible.
    const auto initial = parse_grid_template(prop + ":initial").value();
    const auto length = parse_grid_template(prop + ":123px").value();
    check(value(interpolate_grid(initial, length, .4F)), "auto");
    check(value(interpolate_grid(initial, length, .5F)), "123px");
    check(value(interpolate_grid(length, from, .4F)), "123px");
    check(value(interpolate_grid(length, from, .5F)), value(from));
    check(value(add_grid(from, length)), "123px");
  }
}

void used() {
  // The two longhands are independent. Only the row-list length differs.
  const auto a = parse_grid_template("grid-auto-columns:10px 20px;grid-auto-rows:20px").value();
  const auto b = parse_grid_template(
      "grid-auto-columns:min(25%, 60px) 40px;grid-auto-rows:40px 50px").value();
  const auto half = interpolate_grid(a, b, .5F);
  // Both layout passes reuse the same computed pattern, including its
  // unresolved math; only used values depend on the percentage basis.
  GridElement box(half);
  box.children().push_back(div().col_start(3).row_start(3).build());
  for (float width : {200.0F, 400.0F}) {
    const auto layout = box.layout_grid({.constraints = {.min_size = {width, 200},
                                                        .max_size = {width, 200}}});
    check(layout.columns.resolved_css(), width == 200 ? "30px 30px 30px" : "35px 30px 35px");
    check(layout.rows.resolved_css(), "40px 50px 40px");
  }
}
} // namespace

int main() {
  try {
    patterns();
    used();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

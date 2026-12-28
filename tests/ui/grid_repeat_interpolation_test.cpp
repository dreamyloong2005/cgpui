#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(const GridTemplate& grid, std::string_view property, std::string_view expected) {
  const auto actual = grid_css_value(serialize_grid_css(grid), property, {}, true).value();
  if (actual != expected)
    throw std::runtime_error(std::string(property) + ": expected " + std::string(expected) +
                             ", got " + actual);
}

void automatic(const std::string& property) {
  // Grid §7.2.3.3, CSSWG #3503 (2019-01-23): equal *numeric* counts
  // are required. Identical auto-repeat keywords do not suffice.
  for (const std::string mode : {"auto-fill", "auto-fit"}) {
    const auto a = "10px repeat(" + mode + ", [a] minmax(20px, 1fr)) 40px";
    const auto b = "30px repeat(" + mode + ", [b] minmax(40px, 3fr)) 60px";
    const auto from = parse_grid_template(property + ":" + a).value();
    const auto to = parse_grid_template(property + ":" + b).value();
    check(interpolate_grid(from, to, .25F), property, a);
    check(interpolate_grid(from, to, .5F), property, b);
    check(add_grid(from, to), property, b);
  }
}

void components(const std::string& property) {
  // §7.2.5 computes the integer before comparison. Discrete line names,
  // sizes and minmax bounds must not block compatible sibling components.
  const auto a = parse_grid_template(property +
      ":1fr repeat(calc(1 + 1), [a] 8px auto minmax(4px,1fr) minmax(min-content,20px) [b]) 8px").value();
  const auto b = parse_grid_template(property +
      ":3fr repeat(2, [c] 24px 16px minmax(12px,auto) minmax(8px,40px) [d]) 24px").value();
  check(interpolate_grid(a, b, .25F), property,
        "1.5fr repeat(2, [a] 12px auto minmax(6px, 1fr) minmax(min-content, 25px) [b]) 12px");
  check(interpolate_grid(a, b, .5F), property,
        "2fr repeat(2, [c] 16px 16px minmax(8px, auto) minmax(8px, 30px) [d]) 16px");
  check(add_grid(a, b), property,
        "4fr repeat(2, [c] 32px 16px minmax(16px, auto) minmax(8px, 60px) [d]) 32px");
}

void separate_axes() {
  // Even equal expanded lengths do not rescue a mismatched second
  // section. Reject the whole row list, but still combine the columns.
  const auto a = parse_grid_template("grid:repeat(2, 4px) repeat(4, 8px) / repeat(1, 12px)").value();
  const auto b = parse_grid_template("grid:repeat(2, 8px) repeat(2, 4px 4px) / repeat(1, 24px)").value();
  const auto mid = interpolate_grid(a, b, .5F);
  check(mid, "grid-template-rows", "repeat(2, 8px) repeat(2, 4px 4px)");
  check(mid, "grid-template-columns", "repeat(1, 18px)");
}
} // namespace

int main() {
  try {
    for (const std::string property : {"grid-template-columns", "grid-template-rows"}) {
      automatic(property);
      components(property);
    }
    separate_axes();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

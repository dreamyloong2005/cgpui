#include "grid_test_support.hpp"
#include <iostream>

namespace {
using namespace cgpui;

enum class Constraint { preferred, minimum, maximum };

bool check(float extent, const char* list, std::size_t expected,
           Constraint kind = Constraint::preferred) {
  bool ok = true;
  for (bool columns : {false, true}) {
    const auto css = std::string(columns ? "grid-template-columns:" : "grid-template-rows:") + list;
    Style style;
    auto& size = kind == Constraint::minimum ? style.min_size :
                 kind == Constraint::maximum ? style.max_size : style.preferred_size;
    (columns ? size.width : size.height) = extent;
    GridElement grid(parse_grid_template(css).value(), {.base = style});
    const auto used = grid.layout_grid({});
    const auto& axis = columns ? used.columns : used.rows;
    if (axis.sizes.size() != expected) {
      std::cerr << css << " at " << extent << ": got " << axis.sizes.size()
                << " tracks, expected " << expected << '\n';
      ok = false;
    }
  }
  return ok;
}
} // namespace

int main() {
  // Grid §7.2.3.2: an exact fit is included for both floor and ceil.
  bool ok = check(54, "60% repeat(auto-fill,20%)", 3);
  ok &= check(27, "repeat(auto-fill,4%)", 25);
  ok &= check(27, "repeat(auto-fit,minmax(2%,max(4%,1px)))", 25);
  ok &= check(54, "repeat(2,30%) repeat(auto-fill,10% 10%)", 6, Constraint::maximum);
  ok &= check(34, "repeat(auto-fill,40%);gap:20%", 2);
  ok &= check(34, "repeat(auto-fit,40%);gap:min(20%,10px)", 2);
  ok &= check(33, "60% repeat(auto-fill,20%)", 3, Constraint::minimum);
  // Check floor and ceil on either side of decimal input boundaries.
  ok &= check(100, "repeat(auto-fill,1.1px 3.9000003px)", 38);
  ok &= check(100, "repeat(auto-fill,1.1px 3.8999999px)", 42, Constraint::minimum);
  ok &= check(11, "repeat(auto-fill,1.1px)", 10);
  ok &= check(11.1F, "repeat(auto-fill,3.7px)", 3, Constraint::minimum);
  ok &= check(100, "repeat(auto-fill,calc(max(100%,1px) * 0.10000001))", 9);
  ok &= check(100, "repeat(auto-fill,calc(max(100%,1px) * 0.099999994))", 11, Constraint::minimum);
  // A zero divisor can appear only after resolving the percentage.
  ok &= check(100, "repeat(auto-fill,calc(1px / (3% / 100px - 0.03)))", 1);
  ok &= check(100, "repeat(auto-fill,calc(100% / (1% / 1px - 1)))", 1);
  ok &= check(100, "repeat(auto-fill,calc(-1px / (1% / 1px - 1)))", 100);
  ok &= check(100, "repeat(auto-fill,calc(0px / (1% / 1px - 1)))", 100);
  // The two adjacent representable sizes are NOT exact fits.
  const auto below = std::nextafter(54.F, 0.F);
  const auto above = std::nextafter(54.F, 55.F);
  for (const auto* list : {"repeat(auto-fill,18px)", "repeat(auto-fill,calc(25% + 4.5px))"}) {
    ok &= check(below, list, 2);
    ok &= check(54, list, 3);
    ok &= check(above, list, 3);
    ok &= check(below, list, 3, Constraint::minimum);
    ok &= check(54, list, 3, Constraint::minimum);
    ok &= check(above, list, 4, Constraint::minimum);
  }
  return ok ? 0 : 1;
}

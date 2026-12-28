#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
int failures = 0;

void check(std::string_view label, float value, float expected) {
  // The inputs, residual spaces and expected shares are all exact binary fractions.
  if (value == expected) return;
  std::cerr.precision(7);
  std::cerr << std::fixed << label << ": expected " << expected << ", got " << value << '\n';
  ++failures;
}

void definite(bool rows) {
  const auto sizes = [rows](std::string tracks, float room) {
    const std::string axis = rows ? "rows" : "columns";
    auto spec = parse_grid_template("grid-template-" + axis + ":" + tracks).value();
    GridElement node(spec, {.base = {.preferred_size = {room, room}}});
    const auto layout = node.layout_grid({});
    return (rows ? layout.rows : layout.columns).sizes;
  };

  // §12.7.1: subtract both the fixed track and the gutter before rounding.
  const auto pair = sizes("999999.9375px 1fr;gap:.03125px", 1'000'000);
  check("single gutter", pair.at(1), .03125F);

  // Three gutters total 1,000,000.03125px, between adjacent floats.
  const auto group = sizes("repeat(4,1fr);gap:333333.34375px", 1'000'000.0625F);
  for (const auto size : group) check("three gutters", size, .0078125F);
}

void intrinsic() {
  // §12.7: an item crossing just the first two tracks sets the fraction
  // for the others. The complete four-track extent is representable.
  auto spec = parse_grid_template(
      "display:inline-grid;grid-template-columns:999999.9375px repeat(3,minmax(0,1fr));gap:.03125px").value();
  auto box = grid().grid_template(spec).child(div().col_span(2).w(1'000'000)).build();
  const auto layout = grid_test::grid_node(box).layout_grid({});
  check("intrinsic extent", layout.box.size.width, 1'000'000.125F);
  check("unspanned fraction", layout.columns.sizes.at(3), .03125F);
}

void spanning() {
  // §12.5: this minimum is distributed across four auto minima before
  // any flexible expansion. An oversized base cannot be undone later.
  constexpr float width = 1'000'000.0625F;
  auto spec = parse_grid_template("grid-template-columns:repeat(4,1fr);gap:333333.34375px").value();
  auto box = grid().grid_template(spec).w(width).child(div().col_span(4).w(width)).build();
  const auto layout = grid_test::grid_node(box).layout_grid({});
  for (const auto size : layout.columns.sizes) check("spanning minimum", size, .0078125F);
}
} // namespace

int main() {
  try {
    definite(false);
    definite(true);
    intrinsic();
    spanning();
    return failures ? 1 : 0;
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

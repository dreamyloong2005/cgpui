#include "grid_test_support.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;
int failures = 0;

void check(std::string_view label, float actual, float expected) {
  // The smallest expected track is still normal and distinguishable from
  // zero. An absolute pixel tolerance would mask its loss entirely.
  const float error = std::abs(expected) * (2 * std::numeric_limits<float>::epsilon());
  if (std::abs(actual - expected) <= error) return;
  std::cerr << label << ": expected " << expected << ", got " << actual << '\n';
  ++failures;
}

void definite(bool rows) {
  const auto sizes = [rows](std::string tracks, float room) {
    const std::string axis = rows ? "rows" : "columns";
    auto spec = parse_grid_template("grid-template-" + axis + ": " + tracks).value();
    GridElement node(spec, {.base = {.preferred_size = {room, room}}});
    const auto layout = node.layout_grid({});
    return (rows ? layout.rows : layout.columns).sizes;
  };

  // Both factors are valid floats, but the sum exceeds FLT_MAX.
  const auto pair = sizes("3e38fr 1.5e38fr", 120);
  check("large weight", pair.at(0), 80);
  check("small weight", pair.at(1), 40);
  const auto gap = sizes("repeat(2, 2e38fr); gap:10px", 110);
  check("gutter", gap.at(1), 50);
  // The fraction itself can be smaller than FLT_TRUE_MIN.
  check("tiny unit", sizes("2e38fr", 1e-7F).at(0), 1e-7F);

  // §12.7.1 restarts with the remaining tracks. Subtracting the frozen
  // factor from a rounded total changes the remaining factor by ~2%.
  const auto frozen = sizes("minmax(999999.5px, 1e30fr) 1e24fr", 1'000'000);
  check("frozen", frozen.at(0), 999999.5F);
  check("unfrozen", frozen.at(1), .5F);
}

void intrinsic() {
  // §12.7.1: both spanned tracks freeze (12.5 < 20); the restart
  // returns (100 - 40) / max(1, 0) for the unspanned 1fr track.
  auto partial = grid().grid_template(parse_grid_template(
      "display:inline-grid;grid:10px / minmax(20px,.125fr) minmax(20px,.125fr) 1fr").value())
      .child(div().col_span(2).w(100)).build();
  const auto frozen = grid_test::grid_node(partial).layout_grid({});
  check("all frozen", frozen.box.size.width, 100);
  check("unspanned", frozen.columns.sizes.at(2), 60);

  const auto spec = parse_grid_template(
      "grid-template-columns:minmax(0, 3e38fr) minmax(0, 1.5e38fr)").value();
  auto box = grid().grid_template(spec).child(div().col_span(2).w(120)).build();
  const auto layout = grid_test::grid_node(box).layout_grid({});
  check("indefinite max-content", layout.box.size.width, 120);
  check("indefinite first", layout.columns.sizes.at(0), 80);
  check("indefinite second", layout.columns.sizes.at(1), 40);

  // The first track's base, not an item's contribution, supplies the unit.
  GridElement tiny(parse_grid_template(
      "grid-template-columns:minmax(1e-7px, 2e38fr) minmax(0, 2e38fr)").value());
  const auto result = tiny.layout_grid({});
  check("indefinite tiny unit", result.box.size.width, 2e-7F);
  check("indefinite tiny share", result.columns.sizes.at(1), 1e-7F);
}

void spanning() {
  // §12.5: a specified minimum larger than the container must be
  // distributed in flex ratios, independently of §12.7 expansion.
  for (const std::string suffix : {"0fr", "1fr"}) {
    const auto spec = parse_grid_template("grid-template-columns:1e38fr 2e38fr " + suffix).value();
    auto box = grid().grid_template(spec).w(10).child(div().col_span(3).w(110)).build();
    const auto layout = grid_test::grid_node(box).layout_grid({});
    check("first spanning base", layout.columns.sizes.at(0), 110.0F / 3);
    check("second spanning base", layout.columns.sizes.at(1), 220.0F / 3);
    check(suffix, layout.columns.sizes.at(2), suffix == "0fr" ? 0 : 110.0F / 3e38F);
  }

  // A sum below 1fr still awards 0fr an equal part of the remainder.
  const auto spec = parse_grid_template("grid-template-columns:.25fr .5fr 0fr").value();
  auto box = grid().grid_template(spec).w(10).child(div().col_span(3).w(120)).build();
  const auto layout = grid_test::grid_node(box).layout_grid({});
  check("partial first", layout.columns.sizes.at(0), 40);
  check("partial second", layout.columns.sizes.at(1), 70);
  check("partial remainder", layout.columns.sizes.at(2), 10);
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

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <initializer_list>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

// Two independent intrinsic contributions, without any text/font or WPT
// assumptions. The short physical axis is irrelevant to track sizing.
struct Run final : StyledElement, GridIntrinsicMeasurement {
  Run(bool rows, float minimum, float maximum)
      : StyledElement(Style{}), rows(rows), minimum(minimum), maximum(maximum) {}
  float grid_min_content_width(DpiScale) const override { return rows ? 10 : minimum; }
  std::optional<float> grid_min_content_height(DpiScale) const override {
    if (rows) return minimum;
    return {};
  }
  LayoutOutput layout(LayoutInput in) const override {
    const Size size = constrain_size(rows ? Size{10, maximum} : Size{maximum, 10}, in.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
  bool rows;
  float minimum, maximum;
};

struct Span {
  std::string lines;
  float minimum, maximum;
};

void check(bool rows, std::string tracks, std::initializer_list<Span> spans, std::string expected) {
  const std::string axis = rows ? "row" : "column";
  auto css = "display:grid;place-content:start;grid-template-" + axis + "s:" + tracks;
  GridElement grid(parse_grid_template(css).value(), {.base={.preferred_size={100, 100}}});
  for (const auto& span : spans) {
    auto run = std::make_unique<Run>(rows, span.minimum, span.maximum);
    run->set_grid_placement(parse_grid_placement("grid-" + axis + ":" + span.lines).value());
    grid.children().push_back(std::move(run));
  }
  const auto result = grid.layout_grid({});
  const auto actual = (rows ? result.rows : result.columns).resolved_css();
  if (actual != expected)
    throw std::runtime_error(css + ": expected " + expected + ", got " + actual);
}
} // namespace

int main() {
  try {
    for (bool rows : {false, true}) {
      // Grid §12.5.1: exhaust non-affected capacity before exceeding limits.
      const Span full{"1/-1", 30, 100};
      check(rows, "fit-content(40px) max-content;gap:5px", {{"2", 50, 50}, full}, "40px 55px");
      check(rows, "min-content max-content fit-content(30px);gap:5px",
            {{"2", 30, 60}, full}, "15px 60px 15px");
      // Growth limits: the first track is still infinitely growable.
      check(rows, "min-content fit-content(40px);gap:5px", {full}, "55px 40px");
      check(rows, "min-content fit-content(40px);gap:5px", {{"2", 50, 50}, full}, "45px 50px");
      // §6.6: only 1/3 crosses an auto minimum. Intrinsic minima allocate
      // 50,50,0; content-based minima then split the remaining 50 for 2/4.
      check(rows, "auto min-content min-content", {{"1/3", 100, 100}, {"2/4", 100, 100}},
            "50px 75px 25px");
      const auto explicit_min = rows ? "2/4;min-height:100px" : "2/4;min-width:100px";
      check(rows, "auto min-content min-content", {{"1/3", 100, 100}, {explicit_min, 100, 100}},
            "50px 50px 50px");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

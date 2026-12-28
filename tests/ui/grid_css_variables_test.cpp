#include "cgpui/ui/grid_css_variables.hpp"
#include "cgpui/ui/grid_lanes.hpp"

#include <iostream>
#include <stdexcept>

int main() {
  using namespace cgpui;
  try {
    const auto grid = parse_grid_bound_template(
        "display:grid-lanes; grid-lanes:repeat(auto-fill, var(--Size));",
        "--size:20px;--Size:60px", {.profile=GridCssProfile::lanes}).value();
    const auto lanes = layout_grid_lanes(grid, {}, {.available=300}).value();
    if (lanes.tracks.sizes != std::vector<float>(5, 60.F))
      throw std::runtime_error("case-sensitive var() in auto-fill shorthand");
    const auto regular = parse_grid_bound_template(
        "grid-template-columns:repeat(var(--n),var(--v)); grid-template-rows:var(--n)px",
        "--n:2;--v:30%");
    if (regular) throw std::runtime_error("numeric variable joined with following unit");
    const auto repeated = parse_grid_bound_template(
        "grid-template-columns:repeat(var(--n),var(--v));", "--n:2;--v:30%").value();
    if (repeated.column_repeats.size() != 1 || repeated.column_repeats.front().count != 2 ||
        repeated.column_repeats.front().tracks.front().value != 30)
      throw std::runtime_error("numeric repeat binding");
    const std::string css = "grid-template-columns:var(--size)";
    for (auto bad : {"--a:1px", "size:23px", "--size:1px 2px", "--size:var(--a)", "--size:5px;--size:4px"})
      if (parse_grid_bound_template(css, bad)) throw std::runtime_error("accepted invalid bindings");
    if (parse_grid_bound_template("grid-template-columns:var(--a,1px)", "--a:2px") ||
        parse_grid_bound_template(css, "--size:"))
      throw std::runtime_error("accepted fallback list or empty value");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

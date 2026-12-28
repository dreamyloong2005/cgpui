#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void values(std::string_view property, std::string_view input, std::string_view specified,
            std::string_view computed) {
  const auto css = std::string(property) + ":" + std::string(input);
  const auto value = grid_css_value(css, property);
  if (!value || *value != specified ||
      grid_css_value(css, property, {}, true).value() != computed ||
      grid_css_value(grid_css_text(css).value(), property, {}, true).value() != computed)
    throw std::runtime_error(css + ": " + (value ? *value : value.error().message));
}

void grammar() {
  values("grid-column", "span abs(-2) X", "span calc(2) X", "span 2 X");
  values("grid-row", "sign(-1em)", "sign(-1em)", "-1");
  values("grid-row", "sign(40%)", "sign(40%)", "1");
  values("grid-template-columns", "repeat(abs(-2), 10px)", "repeat(calc(2), 10px)",
         "repeat(2, 10px)");
  values("grid-template-rows", "subgrid repeat(abs(-2), [r])",
         "subgrid repeat(calc(2), [r])", "subgrid repeat(2, [r])");
  values("grid-auto-rows", "ABS(-2px) abs(-1em)", "calc(2px) abs(-1em)", "2px 16px");
  values("grid-auto-columns", "abs(25% - 1em)", "abs(25% - 1em)", "abs(25% - 16px)");
  values("grid-auto-columns", "abs(-25%)", "abs(-25%)", "25%");
  // CSS Values §10.13 retains the units of zero-valued summands.
  for (auto mixed : {"abs(25% + 0px)", "min(30%, 25% + 0px)", "calc(20% + 0px)",
                     "calc(30% + 0px + min(1px, 2%))"})
    values("grid-auto-columns", mixed, mixed, mixed);
  values("grid-template-rows", "abs(20% + 2px - 2px)", "abs(20% + 0px)", "abs(20% + 0px)");
  values("grid-template-rows", "calc(10% - 20%)", "calc(-10%)", "0%");
  values("margin-top", "calc(10% - 20%)", "calc(-10%)", "-10%");
  values("grid-auto-columns", "calc(10px * sign(10px - 1em))",
         "calc(10px * sign(-1em + 10px))", "0px");
  for (auto input : {"abs(2)", "sign(2px)", "abs(2fr)", "abs()", "abs(2px, 3px)",
                     "abs(1 + 2px)", "calc(1px + sign(10%))", "calc(1px * abs(2px))"}) {
    const auto css = std::string("grid-auto-rows:") + input;
    if (parse_grid_template(css) || grid_css_text(css))
      throw std::runtime_error("accepted invalid " + css);
  }
  if (parse_grid_placement("grid-row:sign(2px - 20%)"))
    throw std::runtime_error("Grid line has no length basis");
}

void used() {
  // CSS Values §10.6: sign() must use the resolved argument. In
  // particular 50% of 100px - 50px has sign zero, not positive.
  const auto css = "grid-template-columns:abs(25% - 1em) "
                   "calc(30px + sign(50% - 50px) * 10px) "
                   "calc(1px * abs(sign(50% - 50px))) "
                   "calc(10px * (1 + sign(50% - 50px))) "
                   "calc(1px * max(2, sign(50% - 50px)));"
                   "column-gap:abs(min(50%,30px) - 20px)";
  const auto spec = parse_grid_template(css).value();
  const auto check = [](const GridTemplate& grid, float width, std::string_view sizes, float gap) {
    GridElement box(grid, {.base = {.preferred_size = {width, 100}}});
    const auto tracks = box.layout_grid({}).columns;
    if (tracks.resolved_css() != sizes || tracks.offsets.at(1) - tracks.sizes.at(0) != gap)
      throw std::runtime_error("unexpected abs/sign tracks or gap: " + tracks.resolved_css());
  };
  for (const auto& grid : {spec, parse_grid_template(serialize_grid_css(spec)).value(),
                           parse_grid_template(grid_css_text(css).value()).value()}) {
    check(grid, 40, "6px 20px 1px 0px 2px", 0);
    check(grid, 100, "9px 30px 0px 10px 2px", 10);
    check(grid, 140, "19px 40px 1px 20px 2px", 10);
    check(zoom_grid_template(grid, 2).value(), 280, "38px 80px 2px 40px 4px", 20);
  }
  const auto product = "calc(10px * sign(50% - 50px))";
  values("grid-template-columns", "calc(sign(50% - 50px) * 10px)", product, product);
  const auto sum = "calc(30px + (10px * sign(50% - 50px)))";
  values("grid-template-columns", sum, sum, sum);
  auto repeat = parse_grid_template("grid-template-columns:repeat(auto-fill,abs(50% - 10px))").value();
  check(repeat, 40, "10px 10px 10px 10px", 0);
  check(repeat, 100, "40px 40px", 0);
}
} // namespace

int main() {
  try {
    grammar();
    used();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

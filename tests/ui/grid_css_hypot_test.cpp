#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <cmath>
#include <iostream>

namespace {
using namespace cgpui;

void values(std::string_view property, std::string_view input, std::string_view specified,
            std::string_view computed) {
  const auto css = std::string(property) + ":" + std::string(input);
  const auto value = grid_css_value(css, property);
  if (!value || *value != specified || grid_css_value(css, property, {}, true) != computed ||
      grid_css_value(grid_css_text(css).value(), property, {}, true) != computed)
    throw std::runtime_error(css + ": " + (value ? *value : value.error().message));
}

void grammar() {
  values("grid-template-columns", "hypot(3px, 4px)", "calc(5px)", "5px");
  values("grid-auto-columns", "HYPOT(-1em)", "hypot(-1em)", "16px");
  values("grid-auto-rows", "hypot(3em, 4em)", "hypot(3em, 4em)", "80px");
  values("row-gap", "hypot(-3%, 4%)", "hypot(-3%, 4%)", "5%");
  values("row-gap", "calc(10px + hypot(3px, rem(5px, 0px)))", "calc(NaN * 1px)", "0px");
  values("margin-left", "hypot(40%, 60px - 10%)", "hypot(40%, -10% + 60px)",
         "hypot(40%, -10% + 60px)");
  values("grid-column", "span hypot(2, 3, 6)", "span calc(7)", "span 7");
  values("grid-template-rows", "repeat(hypot(-2), 10px)", "repeat(calc(2), 10px)",
         "repeat(2, 10px)");
  values("grid-column-start", "sign(hypot(-3%, 4%))", "sign(hypot(-3%, 4%))", "1");
  for (auto input : {"hypot()", "hypot(3px,)", "hypot(2, 3px)", "hypot(1fr)",
                     "hypot(1px, 2%, 3)", "hypot(3, 4)", "hypot(0, 10px)"}) {
    const auto css = std::string("grid-auto-rows:") + input;
    if (parse_grid_template(css) || grid_css_text(css))
      throw std::runtime_error("accepted invalid " + css);
  }
  if (parse_grid_placement("grid-row:hypot(3px, 4px)"))
    throw std::runtime_error("accepted length in line number");
}

void check(const GridTemplate& spec, float width, std::string_view expected, float gap) {
  GridElement box(spec, {.base = {.preferred_size = {width, 100}}});
  const auto cols = box.layout_grid({}).columns;
  if (cols.resolved_css() != expected || cols.offsets.at(1) - cols.sizes.at(0) != gap)
    throw std::runtime_error("wrong vector lengths: " + cols.resolved_css());
}

void used() {
  const auto css = "grid-template-columns:hypot(20px, 30%, 60px) hypot(5% - 8px) "
                   "calc(10px * hypot(sign(50% - 50px), 0));column-gap:hypot(3%, 4px)";
  const auto spec = parse_grid_template(css).value();
  for (const auto& t : {spec, parse_grid_template(serialize_grid_css(spec)).value(),
                        parse_grid_template(grid_css_text(css).value()).value()}) {
    check(t, 100, "70px 3px 0px", 5);
    check(zoom_grid_template(t, 2).value(), 200, "140px 6px 0px", 10);
  }
  const auto repeat = parse_grid_template("grid-template-columns:repeat(auto-fill, hypot(30%, 40px))").value();
  check(repeat, 100, "50px 50px", 0);
  check(repeat, 320, "104px 104px 104px", 0);
  const auto nested = parse_grid_template("grid-template-columns:hypot(-10% + 20px) "
      "hypot(30%, 40px) calc(10px + hypot(3px, rem(4px, 50% - 50px)))").value();
  check(nested, 100, "10px 50px 0px", 0);
  check(nested, 320, "12px 104px 15px", 0);
  const auto extreme = parse_grid_template("grid-template-columns:hypot(3e20px, 4e20px)").value();
  if (std::abs(extreme.columns.front().value / 1e20F - 5) > 1e-5F)
    throw std::runtime_error("premature square overflow");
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

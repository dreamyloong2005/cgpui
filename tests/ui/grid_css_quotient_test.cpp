#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void lengths() {
  // CSS Values §10.9: canonical lengths cancel to a dimensionless
  // number. The quotient must not inherit either length's zoom.
  const GridCssContext units{.em = 20, .rem = 10};
  const auto css = "grid-template-columns:clamp(1000px, 1em / 1rem * 1px, none) "
                   "clamp(1600px / 1em * 1px, 1em / 1rem * 1px, none) "
                   "calc(1in / 12px * 3px) repeat(calc(1em / 1rem), 1px)";
  const auto parsed = parse_grid_template(css, units);
  if (!parsed) throw std::runtime_error(parsed.error().message);
  const auto specified = grid_css_value(css, "grid-template-columns", units).value();
  const auto computed = grid_css_value(css, "grid-template-columns", units, true).value();
  if (computed != "1000px 80px 24px repeat(2, 1px)" ||
      specified.find("(1em / 1rem) * 1px") == std::string::npos ||
      grid_css_value("grid-template-columns:" + specified, "grid-template-columns", units, true) != computed)
    throw std::runtime_error(specified + " => " + computed);
  if (grid_css_value("grid-row:calc(70px / 1em)", "grid-row", units, true) != "4" ||
      grid_css_value("grid-row:calc(20% / 5%)", "grid-row", units, true) != "4")
    throw std::runtime_error("typed arithmetic in integer context");
  for (auto input : {"calc(1em / 1px)", "calc(1 / 1px)", "calc(2px / 1em + 4px)",
                     "calc((10px / 2px) * 3fr)", "calc(2em * 1px)"})
    if (parse_grid_template(std::string("grid-auto-columns:") + input))
      throw std::runtime_error("invalid quotient accepted");
}

void used() {
  const auto css = "grid-template-columns:calc(80px / (100% / 20px)) "
                   "calc(1px * (100% / 1em)) calc(10px + (20% / 10%) * 10px)";
  const auto spec = parse_grid_template(css).value();
  const auto check = [](const GridTemplate& t, float width, std::string_view expected) {
    GridElement box(t, {.base = {.preferred_size = {width, 100}}});
    auto used = box.layout_grid({}).columns;
    if (used.resolved_css() != expected)
      throw std::runtime_error("wrong quotient: " + used.resolved_css());
  };
  for (const auto& t : {spec, parse_grid_template(serialize_grid_css(spec)).value(),
                        parse_grid_template(grid_css_text(css).value()).value()}) {
    check(t, 80, "20px 5px 30px");
    check(t, 160, "10px 10px 30px");
    check(zoom_grid_template(t, 2).value(), 320, "20px 20px 60px");
    if (t.columns.at(2).calculation.resolve(0) != 0)
      throw std::runtime_error("lost the zero-basis NaN");
  }
}
} // namespace

int main() {
  try {
    lengths();
    used();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void value(std::string name, std::string input, std::string expected) {
  const auto css = name + ": " + input;
  for (bool computed : {false, true}) {
    const auto result = grid_css_value(css, name, {}, computed);
    if (!result || *result != expected)
      throw std::runtime_error(css + " -> " + result.value_or("invalid"));
  }
  if (grid_css_text(css).value() != name + ": " + expected + ";")
    throw std::runtime_error("declaration block lost numeric precision: " + css);
}

void serialization() {
  value("grid-template-columns", "1e-7px 0.12345678fr 0.9999999%", "0px 0.123457fr 1%");
  value("grid-auto-rows", "1.2000002px minmax(1.2345678px, 2.0000002fr)",
        "1.2px minmax(1.234568px, 2fr)");
  value("grid-template-rows", "0.0000006px 0.0000101px 100.2px", "0.000001px 0.00001px 100.2px");
  value("column-gap", "0.9999999px", "1px");
  value("margin-left", "-1e-8px", "0px");
  value("margin-right", "-1.2345678%", "-1.234568%");
  const auto math = "grid-template-rows:calc(1px / 3)";
  if (grid_css_value(math, "grid-template-rows").value() != "calc(0.333333px)" ||
      grid_css_value(math, "grid-template-rows", {}, true).value() != "0.333333px")
    throw std::runtime_error("math must use the same CSS number writer");
}

void layout() {
  // Rounding is for CSS text only. In particular, a very small flex
  // factor or fixed breadth is still nonzero for Grid §12.
  const auto t = parse_grid_template("grid:1px / 1e-7px 1e-7fr").value();
  const auto used = GridElement(t, {.base={.preferred_size={100, 1}}}).layout_grid({});
  if (t.columns.at(0).value != 1e-7F || t.columns.at(1).value != 1e-7F ||
      used.columns.sizes.at(0) != 1e-7F || used.columns.sizes.at(1) < 9e-6F ||
      used.columns.resolved_css() != "0px 0.00001px")
    throw std::runtime_error("rounded serialized values leaked into layout");
}

void scalar_division() {
  const auto css = "grid-auto-columns:calc(-100% / 3) calc(100% / 3 * 3) "
                   "calc(100% / 3 - 34%) max(10%,100% / 2) abs(-10% / 2)";
  if (grid_css_value(css, "grid-auto-columns", {}, true) != "0% 100% 0% 50% 5%")
    throw std::runtime_error("a scalar divisor must not prevent percentage simplification");
  if (grid_css_value("margin-left:calc(-100% / 2)", "margin-left", {}, true) != "-50%")
    throw std::runtime_error("signed percentages must not be clamped on margins");
  if (grid_css_value("grid-auto-rows:calc(100% / 3)", "grid-auto-rows") != "calc(33.333332%)")
    throw std::runtime_error("rounded reciprocal used instead of division");
  const auto steps = "grid-auto-columns:round(100% / 2,20%) rem(-100% / 2,20%) "
                     "mod(50% / 2,0%) round(100% / 2,20% / 2)";
  if (grid_css_value(steps, "grid-auto-columns", {}, true) != "60% 0% 0% 50%")
    throw std::runtime_error("pure percentage steps were not simplified");
}
} // namespace

int main() {
  try {
    serialization();
    scalar_division();
    layout();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(std::string_view input, std::string_view specified, std::string_view computed) {
  const auto css = std::string("grid-template-columns:") + std::string(input);
  for (bool resolve : {false, true}) {
    const auto expected = resolve ? computed : specified;
    const auto value = grid_css_value(css, "grid-template-columns", {}, resolve).value();
    if (value != expected ||
        grid_css_value(grid_css_text(css).value(), "grid-template-columns", {}, resolve) != expected)
      throw std::runtime_error(css + " => " + value + ", wanted " + std::string(expected));
  }
}

void canonical() {
  check("max(60px, 70px, 20%)", "max(70px, 20%)", "max(70px, 20%)");
  check("min(1in, 5%, 2em, 60px, 1em, 8%)",
        "min(60px, 5%, 2em, 1em, 8%)", "min(16px, 5%, 8%)");
  check("max(1em, 2em, 5%, 1in, 10px)",
        "max(1em, 2em, 5%, 96px)", "max(96px, 5%)");
  check("min(6px, max(1px, 3%, 2px), 1px)",
        "min(1px, max(2px, 3%))", "min(1px, max(2px, 3%))");
  check("max(10% + 0px, 9px, 2px, 11px)", "max(10% + 0px, 11px)", "max(10% + 0px, 11px)");
  check("min(2px + 3px, 4px, 12px)", "calc(4px)", "4px");
  check("calc(2px * max(0, sign(10% - 20px), 1))",
        "calc(2px * max(1, sign(10% - 20px)))", "calc(2px * max(1, sign(10% - 20px)))");
  for (auto input : {"min(1px, 2, 3px)", "max(10%, 20px, 30px, 1)", "max(1, 1px, 2)"})
    if (parse_grid_template(std::string("grid-auto-columns:") + input))
      throw std::runtime_error("folding erased an incompatible type");
}

void layout() {
  const auto spec = parse_grid_template("grid-template-columns:min(10%, 40px, 1em, 50px) "
      "max(1px, 10%, 3px + 10%, 20px);gap:max(1px, 5%, 6px)").value();
  for (const auto& t : {spec, parse_grid_template(serialize_grid_css(spec)).value()}) {
    const auto verify = [&](float width, std::string_view tracks, float gap) {
      GridElement box(t, {.base = {.preferred_size = {width, 100}}});
      auto used = box.layout_grid({}).columns;
      if (used.resolved_css() != tracks || used.offsets.at(1) - used.sizes.at(0) != gap)
        throw std::runtime_error("wrong extrema layout: " + used.resolved_css());
    };
    verify(100, "10px 20px", 6);
    verify(300, "16px 33px", 15);
  }
}
} // namespace

int main() {
  try {
    canonical();
    layout();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

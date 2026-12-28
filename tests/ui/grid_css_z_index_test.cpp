#include "grid_test_support.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;

void check(std::string_view css, std::optional<int> z) {
  const auto p = parse_grid_placement(css);
  if (!p || p->z_index != z)
    throw std::runtime_error("wrong Grid item stack level: " + std::string(css));
  const auto expected = z ? std::to_string(*z) : "auto";
  const auto style = serialize_grid_css(*p);
  if (grid_css_value(css, "z-index", {}, true).value() != expected ||
      grid_css_value(style, "z-index").value() != expected ||
      parse_grid_placement(style).value().z_index != z)
    throw std::runtime_error("stack level lost in CSS serialization: " + std::string(css));
}

void declarations() {
  check("", {});
  check("z-index:0", 0);
  check("z-index:+7; Z-INDEX: -0", 0);
  check("z-index: -17; z-index:AUTO", {});
  check("z-index:0 !important;z-index:42", 0);
  check("z-index:2!important;z-index:auto!important", {});
  check("z-index: +2147483646", 2147483646);
  check("z-index: +2147483648", std::numeric_limits<int>::max());
  check("z-index: -2147483649", std::numeric_limits<int>::min());
  check("z-index:calc(-1.5)", -1);
  check("z-index:calc(2 + 0.5)", 3);
  check("z-index:calc(1e100)", std::numeric_limits<int>::max());
  check("z-index:3;z-index:initial", {});
  const auto css = "order:3;z-index:-2!important;z-index:4;grid-column:2";
  if (parse_grid_placement(css).value().order != 3 ||
      grid_css_text(css).value() != "order: 3; z-index: -2 !important; grid-column: 2;" ||
      grid_css_value("", "z-index").value() != "" ||
      grid_css_value("z-index:calc(2 + 0.5)", "z-index").value() != "calc(2.5)")
    throw std::runtime_error("z-index declaration priority or specified value");
}

void inheritance() {
  for (std::string_view word : {"initial", "unset", "revert", "revert-layer", "inherit"}) {
    const auto css = "z-index:" + std::string(word);
    const GridCssRule path[]{{"z-index:-9!important"}, {css}};
    if (grid_css_value(css, "z-index").value() != word ||
        grid_computed_value(path, "z-index").value() != (word == "inherit" ? "-9" : "auto"))
      throw std::runtime_error("incorrect CSS-wide stack level");
  }
  const GridCssRule path[]{{"z-index:0"}, {"order:3"}};
  if (grid_computed_value(path, "z-index").value() != "auto")
    throw std::runtime_error("z-index must not inherit by default");
}

void invalid() {
  for (const auto* value : {"1.0", "1e2", "3px", "10%", "calc(2px)", "auto 0",
                            "none", "inherit 3", "--1", "1 2", "span", ""}) {
    const auto css = std::string("z-index:") + value;
    if (parse_grid_placement(css) || grid_css_text(css) || grid_css_value(css, "z-index", {}, true))
      throw std::runtime_error("invalid z-index accepted: " + css);
  }
}
} // namespace

int main() {
  try {
    declarations();
    inheritance();
    invalid();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

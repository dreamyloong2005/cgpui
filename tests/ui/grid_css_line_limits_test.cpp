#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

void grammar() {
  for (const std::string name : {"widows", "orphans"}) {
    if (!grid_css_value("", name).value().empty() || grid_css_value("", name, {}, true).value() != "2")
      throw std::runtime_error("missing declaration is inherited, initial computed value is 2");
    for (auto token : {"", "0", "+0", "-0", "-1", "1.0", "1e2", "3px", "2%", "auto", "1 2",
                       "inherit 1", "initial!important 1", "calc(1px)", "calc(50%)"}) {
      const auto css = name + ":" + token;
      if (parse_grid_placement(css) || grid_css_text(css) || grid_css_value(css, name, {}, true))
        throw std::runtime_error("accepted invalid line limit: " + css);
    }
    const auto large = name + ":2147483648";
    if (grid_css_value(large, name).value() != std::to_string(std::numeric_limits<int>::max()))
      throw std::runtime_error("integer implementation limit must not wrap");
  }
  const auto css = "WiDoWs:+003!important; orphans:4; widows:1; orphans:1; break-before:page";
  const auto p = parse_grid_placement(css).value();
  const auto serialized = serialize_grid_css(p);
  const auto copy = parse_grid_placement(serialized).value().breaks;
  if (p.breaks.widows != 3 || p.breaks.orphans != 1 || copy.widows != 3 || copy.orphans != 1 ||
      copy.before != GridBreak::page ||
      grid_css_text(css).value() != "widows: 3 !important; orphans: 1; break-before: page;")
    throw std::runtime_error("line limits lost in cascade or serialization: " + serialized);
}

void calculated() {
  // Values §10: clamp a calculation to the grammar range after rounding.
  const auto css = "orphans:calc(1 - 4);widows:calc(5 / 2)";
  const auto p = parse_grid_placement(css).value();
  if (p.breaks.orphans != 1 || p.breaks.widows != 3 ||
      grid_css_value(css, "orphans").value() != "calc(-3)" ||
      grid_css_value(css, "widows").value() != "calc(2.5)" ||
      grid_css_value(css, "orphans", {}, true).value() != "1" ||
      grid_css_value(css, "widows", {}, true).value() != "3")
    throw std::runtime_error("specified calculation or computed line limit lost");
}

void inheritance() {
  const auto parent = "widows:calc(3 + 1)!important;orphans:1;break-before:page";
  const auto rules = parse_grid_placement(parent).value().breaks;
  for (const std::string keyword : {"inherit", "unset", "revert", "revert-layer"}) {
    const auto css = "widows:9;widows:" + keyword + ";orphans:" + keyword;
    const GridCssRule path[] = {{parent}, {css}, {""}};
    auto child = parse_grid_placement(css).value().breaks;
    if (child.widows || child.orphans || grid_css_value(css, "widows").value() != keyword)
      throw std::runtime_error("cannot resolve inherited limits before the parent is known");
    child.inherit_lines(rules);
    if (child.widows != 4 || child.orphans != 1 || child.before != GridBreak::automatic ||
        grid_computed_value(path, "widows").value() != "4" ||
        grid_computed_value(path, "orphans").value() != "1" ||
        grid_computed_value(path, "break-before").value() != "auto")
      throw std::runtime_error("inherited wrong break properties: " + keyword);
  }
  const GridCssRule path[] = {{parent}, {"widows:1;orphans:INITIAL"}, {""}};
  auto child = parse_grid_placement(path[1].declarations).value().breaks;
  child.inherit_lines(rules);
  if (child.widows != 1 || child.orphans != 2 || grid_computed_value(path, "widows").value() != "1" ||
      grid_computed_value(path, "orphans").value() != "2")
    throw std::runtime_error("parent priority displaced a local or initial value");
}
} // namespace

int main() {
  try {
    grammar();
    calculated();
    inheritance();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

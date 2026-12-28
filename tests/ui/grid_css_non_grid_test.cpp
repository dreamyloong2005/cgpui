#include "cgpui/ui/grid_tree_style.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_tree.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void expect(Result<std::string> result, std::string_view value) {
  if (!result || *result != value)
    throw std::runtime_error("expected " + std::string(value) + "; got " +
                             (result ? *result : result.error().message));
}

void ordinary() {
  // Grid §7.2.6.1: without a Grid box, there are no used tracks. Keep
  // repeats, percentages and subgrid line sets, but resolve lengths.
  for (std::string display : {"none", "contents", "block", "inline", "inline-block",
                              "flex", "inline-table", "list-item", "table-cell"}) {
    const auto css = "display:" + display + ";grid-template:subgrid [] repeat(2, [r]) / "
                     "[s] repeat(auto-fill, 2em) [e] 10%";
    expect(grid_css_value(css, "grid-template-columns", {.em=10}, true),
           "[s] repeat(auto-fill, 20px) [e] 10%");
    expect(grid_css_value(css, "grid-template-rows", {}, true), "subgrid [] repeat(2, [r])");
    expect(grid_css_value(css, "display", {}, true), display);
    expect(grid_css_text(css), "display: " + display + "; grid-template: subgrid [] "
           "repeat(2, [r]) / [s] repeat(auto-fill, 2em) [e] 10%;");
    if (parse_grid_template(css)) throw std::runtime_error("non-Grid became a Grid container");
  }
}

void cascade() {
  const GridCssRule rules[]{
      {"display:flex inline;grid-template:[a] 'one' 2em / 1fr", {.em=9}},
      {"display:none!important;display:grid;grid-template:inherit", {.em=50}},
      {"display:inherit;grid-template:inherit"}};
  expect(grid_computed_value(rules, "display"), "none");
  expect(grid_computed_value(rules, "grid-template"), R"([a] "one" 18px / 1fr)");
  expect(grid_css_text(rules[0].declarations), R"(display: inline-flex; grid-template: [a] "one" 2em / 1fr;)");
  expect(grid_css_text("display:flow-root inline"), "display: inline-block;");
  expect(grid_css_text("display:inline flow list-item"), "display: inline list-item;");
  expect(grid_css_text("display:block flow"), "display: block;");
  expect(grid_css_value("display:initial", "display", {}, true), "inline");
  expect(grid_css_value("", "display", {}, true), "inline");
  expect(grid_css_value("display:unset", "display"), "unset");
  expect(grid_css_value("display:block;grid-template-rows:repeat(auto-fill, auto)",
                        "grid-template-rows", {.profile=GridCssProfile::lanes}, true), "none");
  for (auto value : {"none block", "block inline", "contents grid", "flex grid", "table flex",
                     "grid list-item", "inline-flex block", "table-cell row", "grid-lanes", "junk"}) {
    if (grid_css_text(std::string("display:") + value))
      throw std::runtime_error(std::string("invalid display accepted: ") + value);
  }
}

void live() {
  ElementTree tree;
  const auto root = tree.set_root(std::make_unique<StyledElement>(Style{}));
  const auto child = tree.append_child(root, std::make_unique<StyledElement>(Style{}));
  const GridComputedStyle style(tree, child);
  if (!set_grid_style(tree, root, {"display:none;grid-template-columns:repeat(2, 1em)", {.em=8}}) ||
      !set_grid_style(tree, child, {"display:contents;grid-template-columns:inherit", {.em=24}}))
    throw std::runtime_error("non-Grid declaration rejected");
  expect(style.value("grid-template-columns"), "repeat(2, 8px)");
  if (!set_grid_style(tree, root, {"display:block;grid-template-columns:5em", {.em=4}}))
    throw std::runtime_error("block declaration rejected");
  expect(style.value("grid-template-columns"), "20px");
  expect(style.value("display"), "contents");
}
} // namespace

int main() {
  try {
    ordinary();
    cascade();
    live();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(std::string css, std::string specified, std::string computed) {
  const auto p = parse_grid_placement(css);
  const auto t = parse_grid_template(css);
  if (!p || !t) throw std::runtime_error("overflow declaration rejected: " + css);
  if (grid_css_value(css, "overflow").value() != specified ||
      grid_css_value(css, "overflow", {}, true).value() != computed)
    throw std::runtime_error("wrong overflow value: " + css);
  for (const auto& serialized : {grid_css_text(css).value(), serialize_grid_css(*p), serialize_grid_css(*t)})
    if (grid_css_value(serialized, "overflow", {}, true).value() != computed)
      throw std::runtime_error("overflow lost in " + serialized);
}

void values() {
  check("", "", "visible");
  check("overflow:clip visible", "clip visible", "clip visible");
  check("overflow:hidden clip", "hidden clip", "hidden");
  check("overflow:overlay visible", "auto visible", "auto");
  check("overflow-x:scroll", "", "scroll auto");
  check("overflow:auto;overflow-y:visible;overflow-x:clip", "clip visible", "clip visible");
  check("overflow:clip!important;overflow-x:auto", "clip", "clip");
  check("overflow-x:clip!important;overflow:auto", "", "hidden auto");
  check("overflow:scroll;overflow:unset", "unset", "visible");
  check("overflow-inline:scroll;writing-mode:vertical-lr", "", "auto scroll");
  check("overflow-block:hidden;overflow:clip;writing-mode:vertical-rl", "clip", "clip");
  check("overflow-x:clip;overflow-inline:hidden;overflow-y:visible", "clip visible", "hidden auto");
  check("overflow:clip;overflow-y:auto;overflow-inline:visible", "clip auto", "auto");
  const GridCssRule path[] = {{"overflow-x:scroll"}, {"overflow:inherit;overflow-x:clip"}};
  if (grid_computed_value(path, "overflow").value() != "hidden auto")
    throw std::runtime_error("explicit inheritance requires parent computed longhands");
  const GridCssRule rotated[] = {{"overflow-x:scroll"}, {"overflow-inline:inherit;writing-mode:vertical-rl"}};
  if (grid_computed_value(rotated, "overflow").value() != "auto scroll" ||
      grid_computed_value(rotated, "overflow-block").value() != "auto")
    throw std::runtime_error("parent and child map logical overflow in their own axes");
  for (auto css : {"overflow:", "overflow:scroll auto hidden", "overflow-x:auto auto",
                   "overflow-inline:both", "overflow-y:0", "overflow:initial clip"})
    if (parse_grid_placement(css) || parse_grid_template(css) || grid_css_text(css))
      throw std::runtime_error("accepted invalid overflow");
}

void minimum(bool nested, bool container, std::string declaration, float expected) {
  auto p = parse_grid_placement(container ? "" : declaration).value();
  auto item = nested ? grid().grid_template(parse_grid_template("grid:90px / 10px;" +
                          (container ? declaration : "")).value()).grid_placement(p).child(div()).build()
                     : div().grid_placement(p).child(div().size(10, 90)).build();
  auto root = grid().grid_template(parse_grid_template("grid:auto / 60px").value())
      .size(60, 30).child(std::move(item)).build();
  if (grid_test::grid_node(root).layout_grid({}).rows.sizes.at(0) != expected)
    throw std::runtime_error("wrong automatic minimum: " + declaration);
}
} // namespace

int main() {
  try {
    values();
    for (bool nested : {false, true})
      for (bool container : {false, true}) {
        if (container && !nested) continue;
        for (auto css : {"overflow:clip", "overflow:visible clip", "overflow-y:clip"})
          minimum(nested, container, css, 90);
        for (auto css : {"overflow:auto", "overflow:scroll clip", "overflow-x:hidden"})
          minimum(nested, container, css, 30);
      }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

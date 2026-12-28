#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void round_trip() {
  for (auto contain : {"none", "layout", "paint", "size", "inline-size style", "content",
                       "strict", "size style paint", "inline-size layout style paint"}) {
    for (auto type : {"normal", "inline-size", "size"}) {
      const auto css = std::string("grid-template-rows:subgrid [a];contain:") + contain +
                       ";container-type:" + type;
      const auto before = parse_grid_template(css).value();
      const auto text = serialize_grid_css(before);
      const auto after = parse_grid_template(text).value();
      const auto& a = before.containment;
      const auto& b = after.containment;
      if (a.size != b.size || a.layout != b.layout || a.paint != b.paint ||
          a.style != b.style || a.container_type != b.container_type ||
          before.shares_axis(false) != after.shares_axis(false) || !after.subgrid_rows ||
          before.row_names != after.row_names || serialize_grid_css(after) != text)
        throw std::runtime_error("Containment changed after serializing " + css + " as " + text);
    }
  }
}

void values() {
  const auto check = [](std::string css, std::string specified, std::string computed) {
    if (grid_css_value(css, "contain").value() != specified ||
        grid_css_value(css, "contain", {}, true).value() != computed)
      throw std::runtime_error("Incorrect contain serialization: " + css);
  };
  check("", "", "none");
  check("contain:content", "content", "content");
  check("contain:strict", "strict", "strict");
  check("contain:paint style LAYOUT", "layout style paint", "content");
  check("contain:paint size style layout", "size layout style paint", "strict");
  check("contain:style paint inline-size layout", "inline-size layout style paint",
        "inline-size layout style paint");
  check("contain:size;contain:unset", "unset", "none");
  const auto css = "contain:paint layout!important;contain:none;container-type:inline-size";
  if (grid_css_text(css).value() != "contain: layout paint !important; container-type: inline-size;" ||
      grid_css_value(css, "container-type").value() != "inline-size" ||
      grid_css_value("", "container-type", {}, true).value() != "normal")
    throw std::runtime_error("Containment longhands must cascade independently");
  const GridCssRule path[] = {{"contain:paint layout style;container-type:size"},
                              {"contain:inherit;container-type:unset"}};
  if (grid_computed_value(path, "contain").value() != "content" ||
      grid_computed_value(path, "container-type").value() != "normal")
    throw std::runtime_error("Containment must only inherit on request");
  for (auto invalid : {"contain:paint paint", "contain:strict layout", "contain:size inline-size",
                       "container-type:layout", "container-type:size inline-size"})
    if (grid_css_text(invalid) || grid_css_value(invalid, "contain"))
      throw std::runtime_error(std::string("Accepted invalid containment: ") + invalid);
}
} // namespace

int main() {
  try {
    round_trip();
    values();
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

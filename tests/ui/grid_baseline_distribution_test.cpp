#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void syntax() {
  const auto reset = parse_grid_template("place-content:stretch;place-content:initial").value();
  for (const auto& value : {GridTemplate::css(), reset, parse_grid_template("place-content:normal").value()}) {
    if (value.align_content == GridDistribution::stretch ||
        value.justify_content == GridDistribution::stretch ||
        !serialize_grid_css(value).contains("place-content: normal normal"))
      throw std::runtime_error("normal was prematurely resolved to stretch");
  }
}

void distribution(bool inline_axis, bool reverse, std::string self, std::string content,
                  float size, float start) {
  const std::string axis = inline_axis ? "justify" : "align";
  const auto outer = parse_grid_template("grid:100px / 100px;" + axis + "-items:" + self).value();
  const auto inner = parse_grid_template("grid:auto / auto;" + axis + "-content:" + content +
      (reverse ? ";direction:rtl" : "")).value();
  auto g = grid().grid_template(outer)
      .child(grid().grid_template(inner).size(60, 60)
          .child(div().min_w(20).min_h(20))).build();
  (void)g->layout({});
  const auto& child = grid_test::grid_node(g).children().front();
  const auto box = child->layout_bounds().value();
  if (inline_axis && reverse && box.origin.x != 0)
    throw std::runtime_error("last baseline must use the nested Grid's own RTL self-end");
  const auto item = grid_test::grid_node(child).children()[0]->layout_bounds().value();
  const float offset = inline_axis ? item.origin.x - box.origin.x : item.origin.y - box.origin.y;
  const float actual = inline_axis ? item.size.width : item.size.height;
  if (actual != size || offset != start)
    throw std::runtime_error(axis + " " + self + "/" + content + " size=" +
                             std::to_string(actual) + " origin=" + std::to_string(offset));
}

} // namespace

int main() {
  try {
    syntax();
    for (const bool in : {false, true}) {
      distribution(in, false, "baseline", "normal", 20, 0);
      distribution(in, false, "last baseline", "normal", 20, 40);
      distribution(in, false, "last baseline", "stretch", 60, 0);
      distribution(in, false, "last baseline", "center", 20, 20);
      distribution(in, false, "start", "normal", 60, 0);
    }
    distribution(true, true, "last baseline", "normal", 20, 0);
    distribution(false, false, "baseline", "last baseline", 20, 0);
    distribution(false, false, "last baseline", "baseline", 20, 40);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

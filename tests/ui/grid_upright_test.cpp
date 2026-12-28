#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void writing_context() {
  const auto css = "margin-inline:4px 7px;direction:rtl;writing-mode:vertical-rl;"
                   "text-orientation:upright!important;text-orientation:sideways";
  const auto top = grid_css_value(css, "margin-top", {}, true);
  if (!top || *top != "4px" || grid_css_value(css, "direction", {}, true).value() != "rtl")
    throw std::runtime_error("upright must override used direction without changing computed direction");
  const auto p = parse_grid_placement(css).value();
  if (p.margin.top.value().pixels != 4 || p.margin.bottom.value().pixels != 7 ||
      grid_css_value(serialize_grid_css(p), "text-orientation").value() != "upright")
    throw std::runtime_error("logical inline edge or orientation lost on a vertical grid item");
  const GridCssRule path[]{{"writing-mode:vertical-lr;text-orientation:upright;direction:rtl"},
                           {"margin-inline:5px 6px;direction:inherit;text-orientation:unset"},
                           {"writing-mode:horizontal-tb;margin-inline:inherit"}};
  if (grid_computed_value(std::span(path).first(2), "margin-top").value() != "5px" ||
      grid_computed_value(path, "direction").value() != "rtl" ||
      grid_computed_value(path, "margin-right").value() != "5px")
    throw std::runtime_error("upright override escaped its vertical writing context");
}

void arrangement() {
  for (auto mode : {GridWritingMode::vertical_lr, GridWritingMode::vertical_rl,
                    GridWritingMode::horizontal_tb}) {
    auto spec = parse_grid_template("grid:50px / 30px 70px;direction:rtl").value();
    spec.writing_mode = mode;
    const bool horizontal = mode == GridWritingMode::horizontal_tb;
    const Size extent = horizontal ? Size{100,50} : Size{50,100};
    const auto p = parse_grid_placement("grid-column:1/2;grid-row:1/2").value();
    auto root = div().grid_template(spec).size(extent.width, extent.height)
        .child(div().grid_placement(p)).child(div().absolute().grid_placement(p).inset({})).build();
    auto& node = dynamic_cast<GridElement&>(*root);
    for (auto orientation : {GridTextOrientation::upright, GridTextOrientation::mixed,
                             GridTextOrientation::sideways}) {
      spec.text_orientation = orientation;
      node.set_grid_template(spec);
      const auto layout = node.layout_grid({});
      const bool reverse = horizontal || orientation != GridTextOrientation::upright;
      const float start = reverse ? 70.F : 0.F;
      const Rect expected = horizontal ? Rect{{start,0},{30,50}} : Rect{{0,start},{50,30}};
      grid_test::expect(root, 0, expected);
      grid_test::expect(root, 1, expected);
      if (layout.rtl != reverse || !parse_grid_template(serialize_grid_css(spec)).value().rtl)
        throw std::runtime_error("used and computed directions conflated");
      const GridLaneItem items[]{{p, 30, 30, -1, 50}};
      const auto lanes = layout_grid_lanes(spec, items, {.available=100, .stacking_extent=50}).value();
      const auto box = grid_lane_margin_box(spec, lanes, 0, p, expected.size).value();
      if (box.origin.x != expected.origin.x || box.origin.y != expected.origin.y)
        throw std::runtime_error("lane geometry did not use the vertical inline direction");
    }
  }
}

void self_start() {
  auto root = div().grid_template(parse_grid_template(
      "grid:40px / 60px;direction:rtl;writing-mode:vertical-lr;text-orientation:upright").value())
      .child(div().size(20,10).grid_placement(parse_grid_placement(
          "grid-area:1/1;justify-self:self-start;text-orientation:sideways").value()))
      .child(div().size(20,10).grid_placement(parse_grid_placement(
          "grid-area:1/1;justify-self:self-start").value())).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0,50},{20,10}});
  grid_test::expect(root, 1, {{0,0},{20,10}});
}
} // namespace

int main() {
  try {
    writing_context();
    arrangement();
    self_start();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

void expect(Rect r, float x, float y, float w, float h) {
  if (r.origin.x != x || r.origin.y != y || r.size.width != w || r.size.height != h)
    throw std::runtime_error("unexpected absolute lane box " + std::to_string(r.origin.x) + "," +
        std::to_string(r.origin.y) + " " + std::to_string(r.size.width) + "x" + std::to_string(r.size.height));
}

void reverse() {
  auto spec = parse_grid_template("display:grid-lanes;grid-template-columns:80px 80px;gap:10px;"
      "grid-lanes-direction:column track-reverse fill-reverse", draft).value();
  Style s;
  s.preferred_size = {20, 10};
  StyledElement item(s);
  item.set_position(Position::absolute);
  for (bool rtl : {false, true}) {
    spec.rtl = rtl;
    const auto result = layout_grid_lanes(spec, {}, {.available=200, .stacking_extent=90}).value();
    item.set_grid_placement({});
    expect(place_grid_lane_absolute(spec, result, item).value(), rtl ? 0 : 180, 80, 20, 10);
    item.set_grid_placement(parse_grid_placement("grid-column:2/3").value());
    expect(place_grid_lane_absolute(spec, result, item).value(), rtl ? 30 : 150, 80, 20, 10);
    item.set_grid_placement(parse_grid_placement("grid-column:2/3;justify-self:start;align-self:center").value());
    expect(place_grid_lane_absolute(spec, result, item).value(), 90, 40, 20, 10);
    if (!result.areas.empty()) throw std::runtime_error("absolute lane created in-flow placement");
  }
}

void insets() {
  const auto spec = parse_grid_template("display:grid-lanes;grid-template-rows:30px 50px", draft).value();
  const auto result = layout_grid_lanes(spec, {}, {.columns=false,.available=80,.stacking_extent=200}).value();
  StyledElement item(Style{});
  if (place_grid_lane_absolute(spec, result, item)) throw std::runtime_error("in-flow accepted");
  item.set_position(Position::fixed);
  if (place_grid_lane_absolute(spec, result, item)) throw std::runtime_error("fixed without viewport");
  auto p = parse_grid_placement("grid-row:2/3;inset:10%").value();
  item.set_grid_placement(p);
  item.set_position(Position::absolute);
  expect(place_grid_lane_absolute(spec, result, item, {}, {3,5}).value(), 23, 40, 160, 40);
  if (place_grid_lane_absolute(spec, result, item, {.right=-1}) ||
      place_grid_lane_absolute(spec, result, item, {}, {std::numeric_limits<float>::quiet_NaN(), 0}))
    throw std::runtime_error("invalid lane positioning context accepted");
  p.external_containing_block = Rect{{3, 9}, {300, 400}};
  item.set_grid_placement(p);
  item.set_position(Position::fixed);
  expect(place_grid_lane_absolute(spec, result, item).value(), 33, 49, 240, 320);
  item.set_position(Position::absolute);
  item.set_grid_placement(parse_grid_placement("grid-row:1/2;left:30px;width:50%;height:50%").value());
  expect(place_grid_lane_absolute(spec, result, item, {}, {}, Point{15, 11}).value(), 30, 11, 100, 15);
}
} // namespace

int main() {
  try {
    reverse();
    insets();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

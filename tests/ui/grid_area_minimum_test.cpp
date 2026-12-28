#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/grid_lane_item.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridPlacement parsed(std::string css) {
  auto p = parse_grid_placement(css);
  if (!p) throw std::runtime_error(css + ": " + p.error().message);
  const auto text = serialize_grid_css(*p);
  auto result = parse_grid_placement(text).value();
  if (serialize_grid_css(result) != text) throw std::runtime_error("unstable size: " + css);
  return result;
}

void minimum_cascade() {
  const auto p = parsed("min-width:20px;min-width:min-content;min-width:max-content;"
                        "min-width:fit-content;min-block-size:stretch");
  auto css = serialize_grid_css(p);
  if (grid_css_value(css, "min-inline-size", {}, true).value() != "fit-content" ||
      grid_css_value(css, "min-height").value() != "stretch" || p.limits.min_width ||
      p.limits.min_width_min_content || p.min_width_max_content)
    throw std::runtime_error("minimum keywords must replace prior limits");
  css = serialize_grid_css(parsed("writing-mode:vertical-rl;min-inline-size:stretch;"
      "min-height:unset;min-block-size:fit-content;min-width:7px"));
  if (grid_css_value(css, "min-height").value() != "" ||
      grid_css_value(css, "min-width").value() != "7px")
    throw std::runtime_error("minimum keyword did not reset");
}

// Independently variable min-content and max-content (e.g. two
// unbreakable 30px and 60px runs with a break opportunity in between).
struct Run final : StyledElement, GridIntrinsicMeasurement {
  Run() : StyledElement(Style{}) {}
  bool wrap = false;
  float grid_min_content_width(DpiScale) const override { return 60; }
  LayoutOutput layout(LayoutInput input) const override {
    const auto size = constrain_size({90, wrap && input.constraints.max_size.width >= 100 ? 35.F : 70.F}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void minimum_layout() {
  for (const auto* display : {"grid", "grid-lanes"}) {
    GridElement grid(GridTemplate::css(), {.base={.preferred_size={140,120}}});
    auto& item = grid.children().emplace_back(std::make_unique<Run>());
    const auto check = [&](std::string track, std::string mode, float expected, Size used) {
      const auto css = std::string("display:") + display + ";place-content:start;grid:120px / " + track;
      auto spec = parse_grid_template(css, {.profile=GridCssProfile::lanes}).value();
      grid.set_grid_template(spec);
      item->set_grid_placement(parsed("width:5px;height:5px;max-height:6px;"
          "min-width:" + mode + ";min-height:" + mode));
      const auto result = grid.layout_grid({});
      const auto size = item->layout_bounds().value().size;
      if (result.columns.sizes.at(0) != expected || size.width != used.width || size.height != used.height)
        throw std::runtime_error(css + " min:" + mode + " got " + result.columns.resolved_css() +
            " and " + std::to_string(size.width) + " x " + std::to_string(size.height));
    };
    check("50px", "fit-content", 50, {60,70});
    check("80px", "fit-content", 80, {80,70});
    check("150px", "fit-content", 150, {90,70});
    check("minmax(auto,50px)", "fit-content", 60, {60,70});
    check("min-content", "fit-content", 60, {60,70});
    check("max-content", "fit-content", 90, {90,70});
    check("min-content", "stretch", 5, {5,120});
    check("80px", "stretch", 80, {80,120});
    check("80px", "auto", 80, {5,5});
  }
}

void margin_box() {
  auto root = div().css_grid().size(80,90).child(div().grid_placement(parsed(
      "width:4px;height:6px;min-width:stretch;min-height:stretch;margin:5px;padding:3px"))).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0,0}, {80,90}});
}

void inset_area() {
  auto spec = parse_grid_template("grid:100px / 150px").value();
  GridElement root(spec, {.base={.preferred_size={150,100}}});
  auto& item = root.children().emplace_back(std::make_unique<Run>());
  item->set_position(Position::absolute);
  const auto lanes = layout_grid_lanes(spec, {}, {.available=150, .stacking_extent=100}).value();
  for (bool lane : {false, true}) {
    const auto check = [&](std::string mode, Size expected) {
      item->set_grid_placement(parsed("width:5px;height:5px;inset:10px 40px;"
          "min-width:" + mode + ";min-height:" + mode));
      if (lane) (void)place_grid_lane_absolute(spec, lanes, *item).value();
      else (void)root.layout_grid({});
      const auto r = item->layout_bounds().value();
      if (r.origin.x != 40 || r.origin.y != 10 || r.size.width != expected.width || r.size.height != expected.height)
        throw std::runtime_error((lane ? "lane " : "grid ") + mode + " inset box: " +
            std::to_string(r.size.width) + " x " + std::to_string(r.size.height));
    };
    check("100%", {150,100});
    check("stretch", {70,80});
    check("fit-content", {70,70});
    // Wrapping for a block-size keyword must see the percentage width of
    // the original containing block, not the inset-reduced available width.
    static_cast<Run&>(*item).wrap = true;
    item->set_grid_placement(parsed("width:100%;height:5px;inset:10px 40px;min-height:fit-content"));
    if (lane) (void)place_grid_lane_absolute(spec, lanes, *item).value();
    else (void)root.layout_grid({});
    if (item->layout_bounds().value().size.height != 35)
      throw std::runtime_error("fit-content height used the inset width for a percentage");
    static_cast<Run&>(*item).wrap = false;
  }
}

void premeasured() {
  for (std::string track : {"50px", "min-content", "max-content"}) {
    const auto grid = parse_grid_template("grid-template-columns:" + track).value();
    for (const std::string mode : {"fit-content", "stretch"}) {
      const auto p = parsed("width:5px;height:5px;min-width:" + mode + ";min-height:" + mode);
      const GridLaneBox boxes[]{{p,{60,70},{90,70}}};
      const auto out = layout_grid_lane_boxes(grid, boxes, {.available=140, .stacking_extent=120}).value();
      const bool fit = mode == "fit-content";
      const float width = fit ? (track == "max-content" ? 90 : 60) : (track == "50px" ? 50 : 5);
      if (out.sizes[0].width != width || out.sizes[0].height != (fit ? 70 : 120))
        throw std::runtime_error("incorrect premeasured lane minimum: " + track + " " + mode);
    }
  }
}
} // namespace

int main() {
  try {
    minimum_cascade();
    minimum_layout();
    margin_box();
    inset_area();
    premeasured();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

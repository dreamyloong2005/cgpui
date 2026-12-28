#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A breakable run: 25 tokens of 10px. Its fit-content inline size depends
// on the auto insets, but a percentage always uses the original 200px CB.
class Run final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Run(GridPlacement p) : StyledElement(Style{}) {
    set_position(Position::absolute);
    set_grid_placement(std::move(p));
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 10; }
  LayoutOutput layout(LayoutInput input) const override {
    const auto size = constrain_size({250, 250}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void check(const Rect& box, bool vertical, float origin, float extent) {
  const float used = vertical ? box.size.height : box.size.width;
  const float start = vertical ? box.origin.y : box.origin.x;
  if (used != extent || start != origin)
    throw std::runtime_error("expected " + std::to_string(origin) + "/" + std::to_string(extent) +
        " got " + std::to_string(start) + "/" + std::to_string(used));
}

void external(bool vertical, bool rtl, bool lanes) {
  auto spec = GridTemplate::css();
  if (vertical) spec.writing_mode = GridWritingMode::vertical_rl;
  spec.rtl = rtl;
  GridLaneLayout frame;
  frame.columns = true;
  frame.grid_size = frame.stacking_extent = 30;
  // Static rectangle occupies [20,50] measured from logical start.
  const float low = rtl ? -150 : -20;
  const auto test = [&](const char* css, float distance, float extent) {
    auto p = parse_grid_placement(css).value();
    p.external_containing_block = Rect{{low, low}, {200, 200}};
    Run item(p);
    const float start = rtl ? 30 - distance - extent : distance;
    if (lanes) {
      check(place_grid_lane_absolute(spec, frame, item).value(), vertical, start, extent);
    } else {
      auto g = grid().grid_template(spec).size(30,30).child(std::make_unique<Run>(p)).build();
      (void)g->layout({});
      check(*grid_test::grid_node(g).children().front()->layout_bounds(), vertical, start, extent);
    }
  };
  test("justify-self:start", 0, 180);
  test("justify-self:end", -20, 50);
  test("justify-self:center", -20, 70);
  test("justify-self:safe center", -20, 70);
  test(vertical ? "justify-self:end;height:50%" : "justify-self:end;width:50%", -70, 100);
  test(vertical ? "top:15px;bottom:35px" : "left:15px;right:35px", rtl ? 15 : -5, 150);
}

void nested() {
  auto g = grid().grid_template(parse_grid_template("grid:40px / 20px 30px 150px").value())
      .child(div().css_grid().col_start(2).child(
          std::make_unique<Run>(parse_grid_placement("justify-self:center").value()))).build();
  auto& host = dynamic_cast<GridElement&>(*grid_test::grid_node(g).children().front());
  for (bool forward : {true, false, true}) {
    host.set_static_grid_item(forward);
    (void)g->layout({});
    check(*host.children().front()->layout_bounds(), false, forward ? 0 : 20, forward ? 70 : 30);
  }
}
} // namespace

int main() {
  try {
    for (bool lanes : {false, true})
      for (bool vertical : {false, true})
        for (bool rtl : {false, true}) external(vertical, rtl, lanes);
    nested();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

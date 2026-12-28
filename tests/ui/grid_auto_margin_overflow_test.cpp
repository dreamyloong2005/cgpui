#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

void alignment(bool rtl, bool vertical) {
  auto spec = parse_grid_template(vertical ? "grid:50px / 30px;writing-mode:sideways-lr"
                                           : "grid:30px / 50px").value();
  spec.rtl = rtl;
  const auto run = [&](const char* css, Point at, Size size = {70, 60}) {
    auto p = parse_grid_placement(css).value();
    auto root = grid().grid_template(spec).size(50,30)
        .child(div().size(size.width, size.height).grid_placement(p)).build();
    (void)root->layout({});
    expect(root, 0, {at, size});
    // On a lane grid only the track axis has this alignment space.
    GridLaneLayout lane;
    lane.columns = !vertical;
    lane.grid_size = 50;
    lane.stacking_extent = size.height;
    lane.areas.resize(1);
    lane.areas.front().grid_size = 50;
    const auto box = grid_lane_margin_box(spec, lane, 0, p, size).value();
    if (box.origin.x != at.x) throw std::runtime_error("lane auto margins overrode track overflow");
  };
  // CSS Grid §11.2: auto margins absorb *positive* space. In overflow
  // they are zero and the actual self-alignment again takes effect.
  const float start_x = !vertical && rtl ? -20.F : 0.F;
  const float start_y = vertical && !rtl ? -30.F : 0.F;
  run("margin:auto;place-self:center", {-10,-15});
  run("margin-left:auto;margin-bottom:auto;place-self:safe center", {start_x,start_y});
  run("margin:auto;place-self:end", {-20-start_x,-30-start_y});
  run("margin:auto;place-self:start", {start_x,start_y});
  run("margin:auto;place-self:end", {15,-30-start_y}, {20,60});
  run("margin-left:auto;margin-top:auto;place-self:center", {-10,20}, {70,10});
  run("margin:auto;place-self:end", {15,10}, {20,10});
}
} // namespace

int main() {
  try {
    for (bool rtl : {false,true})
      for (bool vertical : {false,true}) alignment(rtl,vertical);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

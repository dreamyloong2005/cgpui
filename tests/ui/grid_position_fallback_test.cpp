#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// An abspos subject has no baseline group. Its self edges are those
// of the child, even when the container's writing direction differs.
void fallback(bool vertical, bool last, bool rtl) {
  auto spec = GridTemplate::css();
  spec.rtl = rtl;
  if (vertical) spec.writing_mode = GridWritingMode::vertical_lr;
  auto item = parse_grid_placement(vertical ? "writing-mode:horizontal-tb;direction:rtl;inset:0"
                                            : "writing-mode:vertical-rl;direction:rtl;inset:0").value();
  item.justify_self = item.align_self = last ? GridAlign::last_baseline : GridAlign::baseline;
  const Rect wanted{{last ? 0.f : 66.f, last == vertical ? 70.f : 0.f}, {30,10}};
  auto make = [&] { return div().absolute().size(30,10).grid_placement(item).build(); };
  auto g = div().grid_template(spec).size(96,80).child(make()).build();
  (void)g->layout({});
  grid_test::expect(g, 0, wanted);
  GridLaneLayout lanes;
  lanes.columns = !vertical;
  lanes.tracks.names.resize(1);
  lanes.grid_size = 96;
  lanes.stacking_extent = 80;
  auto child = make();
  const auto box = place_grid_lane_absolute(spec, lanes, *child).value();
  if (box.origin.x != wanted.origin.x || box.origin.y != wanted.origin.y)
    throw std::runtime_error("lane fallback must use the same physical edges");
}

void safety() {
  auto first = parse_grid_placement("writing-mode:vertical-rl;justify-self:baseline;inset:0 20px").value();
  auto g = div().css_grid().size(80, 10)
      .child(div().absolute().size(65, 10).grid_placement(first))
      .child(div().absolute().size(90, 10).grid_placement(first)).build();
  (void)g->layout({});
  // The 65px child covers [20,60] while remaining inside [0,80].
  // The 90px one overflows even that, so falls back to container start.
  grid_test::expect(g, 0, {{0,0}, {65,10}});
  grid_test::expect(g, 1, {{0,0}, {90,10}});
}

// Position §2.1.1: a pair of grid lines changes the actual containing
// block but not the original padding box used for overflow alignment.
void track_limit(bool rtl, const char* alignment, float x) {
  auto spec = parse_grid_template("grid:10px / 25px 2px 25px").value();
  spec.rtl = rtl;
  auto p = parse_grid_placement(std::string("grid-column:2/3;direction:ltr;inset:0;justify-self:") +
                                alignment).value();
  auto item = [&] { return div().absolute().size(6,8).grid_placement(p); };
  auto g = grid().grid_template(spec).p(5).child(item()).build();
  (void)g->layout({});
  grid_test::expect(g, 0, {{x,0},{6,8}});
  auto lanes = parse_grid_template("display:grid-lanes;grid-template-columns:25px 2px 25px",
                                   {.profile=GridCssProfile::lanes}).value();
  lanes.rtl = rtl;
  auto frame = layout_grid_lanes(lanes, {}, {.available=52, .stacking_extent=10}).value();
  auto child = item().build();
  auto box = place_grid_lane_absolute(lanes, frame, *child, {5,5,5,5}, {5,5}).value();
  if (box.origin.x != x || box.size.width != 6)
    throw std::runtime_error("lane grid lines changed the original overflow limit");
}
} // namespace

int main() {
  try {
    for (bool vertical : {false,true})
      for (bool last : {false,true})
        for (bool rtl : {false,true}) fallback(vertical, last, rtl);
    safety();
    for (bool rtl : {false, true}) {
      track_limit(rtl, "baseline", 30);
      track_limit(rtl, "last baseline", 26);
      track_limit(rtl, "safe self-end", 26);
      track_limit(rtl, "center", 28);
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

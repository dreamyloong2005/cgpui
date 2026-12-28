#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void definite(bool rtl, bool vertical) {
  auto spec = GridTemplate::css();
  spec.rtl = rtl;
  if (vertical) spec.writing_mode = GridWritingMode::sideways_lr;
  const Size size = vertical ? Size{60,80} : Size{80,60};
  const bool bottom = vertical && !rtl;
  const bool right = !vertical && rtl;
  // Alignment rect [10,50], overflow limit [0,80]. For a 65px subject
  // centered at 30, the closest allowed start is 0, not -2.5.
  const auto check = [&](const char* align, float pos, float length = 65) {
    const auto css = std::string(vertical ? "inset:10px 0 30px;" : "inset:0 30px 0 10px;") +
        "justify-self:" + align;
    auto p = parse_grid_placement(css).value();
    const Size measured = vertical ? Size{60,length} : Size{length,60};
    auto item = [&] { return div().absolute().size(measured.width,measured.height).grid_placement(p); };
    auto root = grid().grid_template(spec).size(size.width, size.height).child(item()).build();
    (void)root->layout({});
    const Rect expected{vertical ? Point{0,pos} : Point{pos,0}, measured};
    grid_test::expect(root, 0, expected);
    GridLaneLayout lanes;
    lanes.columns = true;
    lanes.tracks.names.resize(1);
    lanes.grid_size = 80;
    lanes.stacking_extent = 60;
    auto child = item().build();
    const auto box = place_grid_lane_absolute(spec, lanes, *child).value();
    if (box.origin.x != expected.origin.x || box.origin.y != expected.origin.y)
      throw std::runtime_error("overflow protection missing in lane positioning");
  };
  check("center", 0);
  check("safe center", 0);
  check("unsafe center", -2.5F);
  check("end", right || bottom ? 10.F : 0.F);
  check("unsafe end", right || bottom ? 10.F : -15.F);
  check("start", right || bottom ? 0.F : 10.F);
  check("center", right || bottom ? -10.F : 0.F, 90);
  check("unsafe center", -15, 90);
  check("center", 15, 30);
}

void scrollable_limit(bool rtl) {
  auto spec = GridTemplate::css();
  spec.rtl = rtl;
  const auto p = parse_grid_placement("inset:0 20px;justify-self:start").value();
  auto root = grid().grid_template(spec).size(80,60)
      .child(div().absolute().size(70,60).grid_placement(p)).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  grid_test::expect(root, 0, {{rtl ? 0.F : 10.F,0},{70,60}});
  const auto state = node.layout_grid({}, GridLayoutHost::scrollport);
  grid_test::expect(root, 0, {{rtl ? -10.F : 20.F,0},{70,60}});
  if (state.scroll_size.width != 90) throw std::runtime_error("reachable overflow lost");
}

void builder_override() {
  const auto css = parse_grid_template("place-items:unsafe end;place-content:unsafe end").value();
  const auto p = parse_grid_placement("place-self:unsafe end;inset:0 30px 0 10px").value();
  auto root = grid().grid_template(css).size(80,60).justify_items(GridAlign::center)
      .align_content(GridDistribution::center)
      .child(div().absolute().size(65,60).grid_placement(p).justify_self(GridAlign::center)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0,0},{65,60}});
  const auto& g = grid_test::grid_node(root);
  const auto& t = g.grid_template();
  const auto& c = g.children()[0]->grid_placement();
  if (!t.unsafe_align_items || t.unsafe_justify_items || t.unsafe_align_content || !t.unsafe_justify_content ||
      !c.unsafe_align_self || c.unsafe_justify_self)
    throw std::runtime_error("typed replacement left stale overflow alignment");
}
} // namespace

int main() {
  try {
    for (const bool rtl : {false,true})
      for (const bool vertical : {false,true}) definite(rtl, vertical);
    for (bool rtl : {false,true}) scrollable_limit(rtl);
    builder_override();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

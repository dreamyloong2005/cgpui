#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_scrollport.hpp"
#include "cgpui/ui/grid_scrollport.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridTemplate lanes(std::string css) {
  return parse_grid_template("display:grid-lanes;fit-tolerance:0;" + css,
                             {.profile=GridCssProfile::lanes}).value();
}

void traversal() {
  auto t = lanes("grid-template-columns:40px 40px 40px;grid-lanes-direction:column track-reverse");
  for (bool rtl : {false, true}) {
    t.rtl = rtl;
    auto e = div().grid_template(t).size(100, 100).child(div().size(30, 30)).build();
    const auto port = layout_grid_scrollport(grid_test::grid_node(e),
        {.gutters={17, 13}, .offset={rtl ? 80.F : -80.F, 50}}).value();
    if (!port.horizontal || port.vertical || port.client.size.height != 87 ||
        port.layout.scroll_size.width != 120 || port.layout.columns.offsets[0] != -20 ||
        port.offset.x != (rtl ? 20 : -20) || port.offset.y || port.origin.x != (rtl ? 0 : 20))
      throw std::runtime_error("track-reverse scroll origin must combine with writing direction");
    grid_test::expect(e, 0, {{rtl ? 10.F : 60.F, 0}, {30, 30}});
    const auto visible = grid_test::grid_node(e).layout_grid({});
    if (visible.columns.offsets.front() != 0)
      throw std::runtime_error("visible overflow must not start scrolled");
    grid_test::expect(e, 0, {{rtl ? -10.F : 80.F, 0}, {30, 30}});
  }
  auto fit = lanes("grid-template-columns:40px 40px;grid-lanes-direction:column track-reverse");
  auto e = div().grid_template(fit).size(100, 100).child(div().size(80, 30)).build();
  const auto port = layout_grid_scrollport(grid_test::grid_node(e), {.offset={100, 0}}).value();
  if (port.horizontal || port.offset.x || port.layout.scroll_size.width != 100)
    throw std::runtime_error("an unreachable item edge must not reserve scrollbar space");
  grid_test::expect(e, 0, {{40, 0}, {80, 30}});
}

void both_axes() {
  auto t = lanes("grid-template-rows:60px 60px;grid-lanes-direction:row fill-reverse track-reverse");
  auto e = div().grid_template(t).size(100, 100).child(div().size(60, 60))
      .child(div().size(60, 60)).child(div().size(60, 60)).build();
  const auto port = layout_grid_scrollport(grid_test::grid_node(e),
      {.gutters={17, 13}, .offset={-100, -100}}).value();
  if (!port.horizontal || !port.vertical || port.offset.x != -37 || port.offset.y != -33 ||
      port.origin.x != 37 || port.origin.y != 33 || port.client.origin.x)
    throw std::runtime_error("both reversed axes must use the final client size");
  grid_test::expect(e, 0, {{23, 27}, {60, 60}});
  grid_test::expect(e, 2, {{-37, 27}, {60, 60}});
  const GridLaneItem items[]{{.stacking_size=60}, {.stacking_size=60}, {.stacking_size=60}};
  const Size outer[]{{60, 60}, {60, 60}, {60, 60}};
  const auto r = layout_grid_lane_scrollport(t, items, outer, {100, 100}, {}, {17, 13}).value();
  if (r.scroll.width != 120 || r.scroll.height != 120 || r.lanes.tracks.offsets[0] != -33 ||
      r.boxes[2].origin.x != -37 || r.boxes[0].origin.y != 27)
    throw std::runtime_error("premeasured and element layouts disagree about reversed traversal");
}
} // namespace

int main() {
  try {
    traversal();
    both_axes();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

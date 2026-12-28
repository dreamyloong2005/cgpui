#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §10.2 and Align §4.2: a statically positioned subject has no
// baseline peers. Self-start/end refer to the child, not the Grid.
void directions(bool vertical, bool last, bool inherit, bool external, bool overflow) {
  auto spec = GridTemplate::css();
  if (vertical) spec.writing_mode = GridWritingMode::vertical_rl;
  else spec.rtl = true;
  auto p = parse_grid_placement("writing-mode:horizontal-tb;direction:ltr").value();
  const auto value = last ? GridAlign::last_baseline : GridAlign::baseline;
  if (inherit) spec.justify_items = spec.align_items = value;
  else p.justify_self = p.align_self = value;
  if (external) p.external_containing_block = Rect{{-50, -50}, {200, 200}};
  const Size size = overflow ? Size{36, 29} : Size{10, 8};
  // Align §4.4.1.2: safe self alignment ultimately falls back to
  // container start if the subject cannot fit its overflow limit.
  const bool local_overflow = overflow && !external;
  const Rect expected{{last || local_overflow ? 30-size.width : 0,
                        last && !local_overflow ? 20-size.height : 0}, size};
  auto make = [&] { return div().absolute().size(size.width, size.height).grid_placement(p).build(); };
  auto root = div().grid_template(spec).size(30, 20).child(make()).build();
  (void)root->layout({});
  grid_test::expect(root, 0, expected);
  GridLaneLayout lanes;
  lanes.columns = !vertical;
  lanes.tracks.names.resize(1);
  lanes.grid_size = 30;
  lanes.stacking_extent = 20;
  auto child = make();
  const auto lane = place_grid_lane_absolute(spec, lanes, *child).value();
  if (lane.origin.x != expected.origin.x || lane.origin.y != expected.origin.y)
    throw std::runtime_error("incorrect static baseline fallback on a lane");
}

void small_area(bool rtl) {
  auto t = parse_grid_template("grid:12px / 25px 2px 25px").value();
  t.rtl = rtl;
  auto root = div().grid_template(t).p(5)
      .child(div().absolute().size(6, 8).grid_placement(parse_grid_placement(
          "grid-area:1/2/2/3;direction:ltr;justify-self:baseline").value()))
      .child(div().absolute().size(6, 8).grid_placement(parse_grid_placement(
          "grid-area:1/2/2/3;direction:ltr;justify-self:last baseline").value()))
      .child(div().absolute().size(6, 8).grid_placement(parse_grid_placement(
          "grid-area:1/2/2/3;direction:ltr;justify-self:safe self-end").value())).build();
  (void)root->layout({});
  // Position §2.1.1: the 2px track determines alignment, but the
  // original 62px padding box leaves space for either self edge.
  for (int i = 0; i < 3; ++i) grid_test::expect(root, i, {{i ? 26.F : 30.F, 5}, {6, 8}});
}

void forwarded(bool grid, bool last) {
  auto p = parse_grid_placement(last ? "direction:rtl;justify-self:last baseline"
                                     : "direction:rtl;justify-self:baseline").value();
  auto leaf = div().absolute().grid_placement(p).size(10, 8).build();
  auto& child = *leaf;
  auto box = grid ? div().css_grid() : div();
  auto host = std::move(box).col_start(2).child(std::move(leaf)).build();
  if (grid) dynamic_cast<GridElement&>(*host).set_static_grid_item(true);
  auto root = div().grid_template(parse_grid_template("grid:20px / 20px 30px 50px").value())
      .child(std::move(host)).build();
  (void)root->layout({});
  if (child.layout_bounds()->origin.x != (last ? 20 : 40))
    throw std::runtime_error("forwarding changed the static-position fallback edge");
}
} // namespace

int main() {
  try {
    small_area(true);
    small_area(false);
    for (bool last : {false, true})
      for (bool vertical : {false, true}) {
        for (bool inherit : {false, true})
          for (bool external : {false, true})
            for (bool overflow : {false, true}) directions(vertical, last, inherit, external, overflow);
        forwarded(vertical, last);
      }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

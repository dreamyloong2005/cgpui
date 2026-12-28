#include "grid_test_support.hpp"
#include "cgpui/ui/grid_positioning_host.hpp"

#include <iostream>

namespace {
using namespace cgpui;
class Host final : public StyledElement, public GridPositioningHost {
 public:
  Host() : StyledElement(Style{}) {
    children().push_back(div().absolute().left(0).top(0).size(40, 40).bg(rgb(0, 255, 0)).build());
    children().front()->assign_id({42});
  }
  std::optional<Point> grid_static_position(const Element&) const override { return Point{}; }
};

void verify(const Element& root, bool above) {
  PaintList paint;
  root.paint(paint);
  const auto commands = paint.commands();
  if (commands.size() != 2 || commands[above ? 1 : 0].solid_rect.color.g != 1 ||
      root.hit_test({10, 10}).value != (above ? 42 : 43))
    throw std::runtime_error("positioned descendant must paint once and receive the top hit");
}

void test() {
  GridElement grid(parse_grid_template("grid:40px / 40px").value());
  auto host = std::make_unique<Host>();
  auto& box = *host;
  auto other = div().col_start(1).row_start(1).bg(rgb(255, 0, 0)).build();
  other->assign_id({43});
  auto p = parse_grid_placement("grid-area:1/1").value();
  box.set_grid_placement(p);
  grid.children().push_back(std::move(host));
  grid.children().push_back(std::move(other));
  (void)grid.layout_grid({});
  verify(grid, true);
  // A separate traversal of the host must not inherit a prior exclusion.
  PaintList own;
  box.paint(own);
  if (own.commands().size() != 1 || box.hit_test({10,10}).value != 42) throw std::runtime_error("stale traversal");
  p.stack_level_zero = true;
  box.set_grid_placement(p);
  grid.children()[1]->set_grid_placement(p);
  (void)grid.layout_grid({});
  verify(grid, false);
  p.stack_level_zero = false;
  p.order = 1;
  box.set_grid_placement(p);
  (void)grid.layout_grid({});
  verify(grid, true);
}

// A static block can supply the hypothetical anchor while a non-Grid
// ancestor supplies the percentage basis. The two origins are unrelated.
void external_host() {
  struct StaticBlock final : StyledElement, GridPositioningHost {
    StaticBlock() : StyledElement(Style{}) {}
    std::optional<Point> grid_static_position(const Element&) const override { return Point{6, 8}; }
    LayoutOutput layout(LayoutInput input) const override {
      const auto size = constrain_size({40, 40}, input.constraints);
      set_layout_bounds({.size=size});
      return {.size=size};
    }
  };
  GridElement grid(parse_grid_template("grid:40px / 30px 40px").value());
  auto host = std::make_unique<StaticBlock>();
  host->set_grid_placement(parse_grid_placement("grid-area:1/2").value());
  auto& child = host->children().emplace_back(div().absolute().w_pct(50).h_pct(100).bg(rgb(0,255,0)).build());
  child->assign_id({42});
  grid.children().push_back(std::move(host));
  auto cover = div().col_start(2).row_start(1).bg(rgb(255,0,0)).build();
  cover->assign_id({43});
  grid.children().push_back(std::move(cover));
  for (float w : {120.F, 100.F}) {
    GridPlacement p{.external_containing_block=Rect{{-10, -20}, {w, 60}}};
    child->set_grid_placement(p);
    const auto frame = grid.layout_grid({});
    const auto r = child->layout_bounds();
    if (!r || r->origin.x != 36 || r->origin.y != 8 || r->size.width != w/2 || r->size.height != 60 ||
        frame.scroll_size.width != 70 || grid.hit_test({38,10}).value != 42)
      throw std::runtime_error("external percentage basis or static block anchor");
    PaintList ink;
    grid.paint(ink);
    if (ink.commands().size() != 2 || ink.commands().back().solid_rect.color.g != 1)
      throw std::runtime_error("external descendant painted out of order or more than once");
  }
}

void inset_subgrid() {
  auto root = div().css_grid().grid_cols({GridTrack::repeat(8, GridTrack::px(30))})
      .grid_rows({GridTrack::px(40)})
      .child(div().css_grid().subgrid_cols().col_span_full().pl(10).pr(33)
          .border_width(EdgeSizes::all(3))
          .child(div().absolute().col_start(3).col_end(-1).left(0).right(0).top(0).h(10)))
      .build();
  (void)root->layout({});
  // The final content edge lies six pixels before the last track start.
  grid_test::expect(grid_test::grid_node(root).children()[0], 0, {{60, 3}, {144, 10}});
}

void static_subgrid() {
  GridElement grid(parse_grid_template("grid:20px 40px/30px 50px 60px").value());
  auto nested = std::make_unique<GridElement>(parse_grid_template(
      "grid:auto/subgrid;align-items:end;direction:rtl").value());
  auto& host = *nested;
  host.set_grid_placement(parse_grid_placement("grid-area:2/2/3/4").value());
  auto probe = div().absolute().col_start(1).col_end(2).left(0).right(0).h(10).bg(rgb(0,255,0)).build();
  probe->assign_id({42});
  auto& child = *probe;
  host.children().push_back(std::move(probe));
  grid.children().push_back(std::move(nested));
  // A local containing block changes coordinates, not stacking. Cover
  // both possible locations to exercise paint order in either case.
  auto cover = div().col_start(1).col_end(-1).row_start(2).bg(rgb(255,0,0)).build();
  cover->assign_id({43});
  grid.children().push_back(std::move(cover));
  for (bool forward : {true, false, true}) {
    host.set_static_grid_item(forward);
    const auto snapshot = grid.layout_grid({});
    const auto [origin, size] = child.layout_bounds().value();
    if (snapshot.subgrids.size() != 1 || !snapshot.subgrids[0].columns.subgrid ||
        origin.x != (forward ? 0 : 80) || origin.y != 50 || size.width != (forward ? 30 : 60) ||
        size.height != 10 || grid.hit_test({10,55}).value != (forward ? 42 : 43) ||
        grid.hit_test({90,55}).value != (forward ? 43 : 42))
      throw std::runtime_error("wrong absolute containing grid or static alignment: " +
          std::to_string(origin.x) + "," + std::to_string(origin.y) + " " + std::to_string(size.width));
    PaintList ink;
    grid.paint(ink);
    if (ink.commands().size() != 2 || ink.commands().back().solid_rect.color.g != 1)
      throw std::runtime_error("double or incorrectly ordered nested absolute paint");
  }
  const auto original = child.grid_placement();
  auto local = original;
  local.external_containing_block = Rect{{8,11}, {25,14}};
  child.set_grid_placement(local);
  (void)grid.layout_grid({});
  const auto r = child.layout_bounds().value();
  if (host.grid_static_position(child) || r.origin.x != 38 || r.size.width != 25)
    throw std::runtime_error("ancestor took over the nested Grid's external containing block");
  child.set_grid_placement(original);
  host.set_grid_template(parse_grid_template("contain:layout;grid:40px/55px 55px").value());
  (void)grid.layout_grid({});
  if (host.grid_static_position(child) || child.layout_bounds()->size.width != 55)
    throw std::runtime_error("positioned descendant escaped containment");
}
} // namespace

int main() {
  try {
    test();
    external_host();
    inset_subgrid();
    static_subgrid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

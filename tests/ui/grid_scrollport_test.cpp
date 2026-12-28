#include "grid_test_support.hpp"
#include "cgpui/ui/grid_scrollport.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;

void overflow() {
  using O = GridOverflow;
  auto item = div().grid_template(*parse_grid_template("grid:101px / 90px")).size(100, 100).build();
  auto& root = dynamic_cast<GridElement&>(*item);
  GridScrollbarOptions bars{.gutters = {17, 13}};
  auto port = layout_grid_scrollport(root, bars);
  if (!port || !port->horizontal || !port->vertical || port->client.size.width != 83 ||
      port->client.size.height != 87 || port->layout.scroll_size.width != 90 ||
      port->layout.scroll_size.height != 101 || port->frame.width != 100 || port->frame.height != 100)
    throw std::runtime_error("empty tracks must reflow for both classic scrollbars");
  port = layout_grid_scrollport(root, {});
  if (!port || port->horizontal || !port->vertical || port->client.size.width != 100)
    throw std::runtime_error("overlay scrollbars must not reserve space");
  root.set_grid_template(*parse_grid_template("direction:rtl;grid:101px / 100%"));
  port = layout_grid_scrollport(root, bars);
  if (!port || !port->vertical || port->horizontal || port->client.origin.x != 17 ||
      port->layout.columns.sizes.at(0) != 83 || port->layout.scroll_size.width != 83)
    throw std::runtime_error("RTL gutter or percentage track basis");
  root.set_grid_template(*parse_grid_template("grid:100% / 100%"));
  port = layout_grid_scrollport(root, bars);
  if (!port || port->horizontal || port->vertical || port->client.origin.x ||
      port->layout.columns.sizes.at(0) != 100 || root.style().preferred_size.width != 100)
    throw std::runtime_error("scrollbar state leaked into relayout");
  root.set_grid_template(*parse_grid_template("grid:150px / 150px"));
  port = layout_grid_scrollport(root, {O::hidden, O::scroll, {17, 13}});
  if (!port || port->horizontal || !port->vertical || port->layout.scroll_size.width != 150)
    throw std::runtime_error("hidden overflow still has scrollable extent");
  for (float value : {-1.F, std::numeric_limits<float>::infinity(), 120.F})
    if (layout_grid_scrollport(root, {.gutters = {value, 13}}))
      throw std::runtime_error("invalid classic gutter");
  root.set_grid_template(*parse_grid_template("writing-mode:vertical-rl;direction:rtl;grid:120px / 130px"));
  bars.offset = {-100, -100};
  port = layout_grid_scrollport(root, bars);
  if (!port || port->offset.x != -37 || port->offset.y != -43 || port->client.origin.x != 0)
    throw std::runtime_error("reversed physical scroll origin");
  bars.offset = {20, 40};
  port = layout_grid_scrollport(root, bars);
  if (!port || port->offset.x || port->offset.y) throw std::runtime_error("scrolling before start edge");
  bars.offset = {0, std::numeric_limits<float>::quiet_NaN()};
  if (layout_grid_scrollport(root, bars)) throw std::runtime_error("invalid offset");
}

void intrinsic() {
  auto item = div().grid_template(*parse_grid_template("inline-size:fit-content"))
      .child(div().size(100, 100)).build();
  const auto port = layout_grid_scrollport(grid_test::grid_node(item),
      {GridOverflow::scroll, GridOverflow::scroll, {17, 13}});
  if (!port || !port->horizontal || !port->vertical || port->frame.width != 117 ||
      port->frame.height != 113 || port->layout.scroll_size.width != 100 ||
      port->layout.scroll_size.height != 100)
    throw std::runtime_error("classic gutters should increase intrinsic dimensions");
  grid_test::expect(item, 0, {{0, 0}, {100, 100}});
}
} // namespace

int main() {
  try {
    overflow();
    intrinsic();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §10.1: [0,30] × [0,40] belongs to the outer LTR Grid.
// Position §5 and Align §4.1: start follows that containing block,
// but self-start follows the subject, which inherits from the inner Grid.
void placed(const char* parent, const char* css, Point expected) {
  auto item = parse_grid_placement(std::string("grid-area:1/1/2/2;inset:0;") + css).value();
  auto child = div().absolute().grid_placement(item).size(10, 10).build();
  const auto& leaf = *child;
  auto inner = div().grid_template(parse_grid_template(parent).value())
      .row_start(1).col_start(2).child(std::move(child)).build();
  dynamic_cast<GridElement&>(*inner).set_static_grid_item(true);
  auto outer = div().grid_template(parse_grid_template("grid:40px / 30px 50px").value())
      .child(std::move(inner)).build();
  (void)outer->layout({});
  const auto r = leaf.layout_bounds().value();
  if (r.origin.x != expected.x || r.origin.y != expected.y ||
      r.size.width != 10 || r.size.height != 10)
    throw std::runtime_error(std::string(parent) + " > " + css + ": expected " +
        std::to_string(expected.x) + "," + std::to_string(expected.y) + "; got " +
        std::to_string(r.origin.x) + "," + std::to_string(r.origin.y) + " " +
        std::to_string(r.size.width) + "x" + std::to_string(r.size.height));
}

void parallel() {
  const auto* rtl = "direction:rtl";
  placed(rtl, "place-self:start", {0, 0});
  placed(rtl, "place-self:end", {20, 30});
  placed(rtl, "place-self:self-start", {20, 0});
  placed(rtl, "place-self:self-end", {0, 30});
  placed(rtl, "direction:ltr;place-self:self-start", {0, 0});
  placed(rtl, "place-self:baseline", {20, 0});
  placed(rtl, "place-self:last baseline", {0, 30});
}

void orthogonal() {
  const auto* vertical = "writing-mode:vertical-rl;direction:rtl";
  placed(vertical, "place-self:start", {0, 0});
  placed(vertical, "place-self:end", {20, 30});
  placed(vertical, "place-self:self-start", {20, 30});
  placed(vertical, "place-self:self-end", {0, 0});
  placed(vertical, "place-self:self-start;direction:ltr", {20, 0});
  placed(vertical, "place-self:self-start;writing-mode:vertical-lr", {0, 30});
  // Upright changes used vertical inline direction, not inherited RTL.
  const auto* upright = "writing-mode:vertical-rl;direction:rtl;text-orientation:upright";
  placed(upright, "place-self:self-start", {20, 0});
  placed(upright, "place-self:self-start;text-orientation:sideways", {20, 30});
  placed(upright, "place-self:self-start;writing-mode:horizontal-tb", {20, 0});
}

// The static parent's end is the scrollport's start. Only the original
// containing block determines the direction of reachable overflow.
void forwarded_scroll(bool nested_grid, bool rtl) {
  auto outer = parse_grid_template("grid:20px / 30px 20px").value();
  outer.rtl = rtl;
  auto inner = GridTemplate::css();
  inner.rtl = !rtl;
  auto leaf = div().absolute().size(40, 10).justify_self(GridAlign::safe_end).build();
  const auto& child = *leaf;
  auto wrapper = nested_grid ? div().grid_template(inner) : div().grid_placement({.rtl = !rtl});
  auto host = std::move(wrapper).col_start(2).child(std::move(leaf)).build();
  if (nested_grid) dynamic_cast<GridElement&>(*host).set_static_grid_item(true);
  auto root = div().grid_template(outer).size(50, 20).child(std::move(host)).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  if (child.layout_bounds()->origin.x != (rtl ? 0 : 10))
    throw std::runtime_error("forwarded child escaped the original containing block");
  const auto result = node.layout_grid({}, GridLayoutHost::scrollport);
  if (child.layout_bounds()->origin.x != (rtl ? -20 : 30) || result.scroll_size.width != 70)
    throw std::runtime_error("forwarded child lost reachable scrollable overflow");
}
} // namespace

int main() {
  try {
    parallel();
    orthogonal();
    for (bool nested : {false, true})
      for (bool rtl : {false, true}) forwarded_scroll(nested, rtl);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

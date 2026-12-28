#include "grid_test_support.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using W = FlexWritingMode;

// CSS Align §4.1: self-start follows the subject's writing mode, not
// the Grid's or the direction of a reversed flex line.
void direction(bool absolute, bool last, bool baseline) {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.set_box_style(Style{.preferred_size = {20, 30}});
  if (absolute) flex.set_position(Position::absolute);
  const auto keyword = baseline ? (last ? "last baseline" : "baseline")
                                : (last ? "self-end" : "self-start");
  const auto css = std::string("place-self:") + keyword;
  flex.set_grid_placement(parse_grid_placement(css).value());
  auto root = grid().grid_template(parse_grid_template("grid:100px / 100px").value())
      .child(std::move(child)).build();
  const auto check = [&](W mode, bool rtl, bool upright, bool right, bool bottom) {
    flex.set_css_style({.direction = FlexFlow::row_reverse, .writing_mode = mode,
                        .rtl = rtl, .upright = upright});
    (void)root->layout({});
    grid_test::expect(root, 0, {{right != last ? 80.f : 0.f, bottom != last ? 70.f : 0.f}, {20, 30}});
  };
  check(W::horizontal_tb, true, false, true, false);
  check(W::vertical_rl, false, false, true, false);
  check(W::vertical_lr, true, false, false, true);
  check(W::vertical_rl, true, true, true, false);
  check(W::sideways_lr, false, false, false, true);
  check(W::sideways_rl, true, false, true, true);
  check(W::horizontal_tb, false, false, false, false);
  if (flex.grid_placement().rtl || flex.grid_placement().writing_mode ||
      flex.grid_placement().text_orientation)
    throw std::runtime_error("measuring a Flex subject changed its placement");
  // When the outer placement supplies a value it takes precedence.
  flex.set_grid_placement(parse_grid_placement(css + ";direction:ltr").value());
  check(W::horizontal_tb, true, false, false, false);
  check(W::vertical_rl, true, false, true, false);
}

void legacy() {
  auto child = std::make_unique<FlexElement>(FlexDirection::row);
  child->set_box_style(Style{.preferred_size = {20, 30}});
  auto root = grid().grid_template(parse_grid_template(
      "grid:100px / 100px;direction:rtl;place-items:self-start").value())
      .child(std::move(child)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{80, 0}, {20, 30}});
}
} // namespace

int main() {
  try {
    for (bool absolute : {false, true})
      for (bool last : {false, true})
        for (bool baseline : {false, true}) direction(absolute, last, baseline);
    legacy();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

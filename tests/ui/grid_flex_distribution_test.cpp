#include "grid_test_support.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using A = FlexAlign;

void wrapped() {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.set_box_style(Style{.preferred_size = {40, 60}});
  for (int i = 0; i < 2; ++i) flex.append_child(div().size(40, 10).build());
  auto root = grid().grid_template(parse_grid_template("grid:60px / 40px;align-items:last baseline").value())
      .child(std::move(child)).build();
  const auto check = [&](std::string self, A content, float y1, float y2) {
    flex.set_css_style({.wrap = FlexWrap::wrap, .align_content = content});
    flex.set_grid_placement(parse_grid_placement("align-self:" + self).value());
    (void)root->layout({});
    const auto items = flex.children();
    if (items[0]->layout_bounds()->origin.y != y1 || items[1]->layout_bounds()->origin.y != y2 ||
        flex.block_baseline(false) != y1 + 10 || flex.block_baseline(true) != y2 + 10 ||
        flex.css_style()->align_content != content)
      throw std::runtime_error(self + " failed to distribute Flex lines before baseline alignment");
  };
  check("auto", A::normal, 40, 50);
  check("baseline", A::normal, 0, 10);
  check("baseline", A::last_baseline, 0, 10);
  check("last baseline", A::baseline, 40, 50);
  check("last baseline", A::stretch, 0, 30);
  check("last baseline", A::center, 20, 30);
  check("center", A::normal, 0, 30);
  check("last baseline", A::normal, 40, 50);
}

void inline_axis(bool reverse, bool last) {
  auto child = std::make_unique<FlexElement>(FlexStyle{
      .direction = reverse ? FlexFlow::row_reverse : FlexFlow::row});
  const auto& flex = *child;
  child->set_box_style(Style{.preferred_size = {40, 20}});
  child->append_child(div().size(10, 10).build());
  const auto t = parse_grid_template(last ? "grid:20px / 40px;justify-items:last baseline"
                                          : "grid:20px / 40px;justify-items:baseline");
  auto root = grid().grid_template(*t).child(std::move(child)).build();
  (void)root->layout({});
  if (flex.children().front()->layout_bounds()->origin.x != (last ? 30 : 0))
    throw std::runtime_error("logical distribution must be independent of flex-direction");
}

void percentage(bool relative) {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.set_grid_placement(parse_grid_placement(relative ? "height:50%" : "height:50px").value());
  for (int i = 0; i < 2; ++i) flex.append_child(div().size(40, 10).build());
  auto root = grid().grid_template(parse_grid_template(
      "grid:100px / 40px 40px;align-items:last baseline").value())
      .h(100).child(std::move(child)).child(div().size(20, 20)).build();
  const auto check = [&](A distribution, float line) {
    flex.set_css_style({.wrap = FlexWrap::wrap, .align_content = distribution});
    (void)root->layout({});
    grid_test::expect(root, 0, {{0, 50}, {40, 50}});
    grid_test::expect(root, 1, {{40, line - 20}, {20, 20}});
    if (flex.block_baseline(true) != line - 50 ||
        flex.children().back()->layout_bounds()->origin.y != line - 10)
      throw std::runtime_error("Flex baseline must use the final distributed line");
  };
  check(A::normal, 100);
  check(A::center, 85);
  check(A::start, 70);
  check(A::space_between, 100);
  // An intrinsic row excludes the percentage-dependent item (§11.4).
  // Its own normal distribution must resume, even as the row ends up
  // with precisely the same 100px allocation.
  auto& grid = dynamic_cast<GridElement&>(*root);
  grid.set_grid_template(parse_grid_template("grid:auto / 40px 40px;align-items:last baseline").value());
  flex.set_css_style({.wrap = FlexWrap::wrap});
  (void)root->layout({});
  grid_test::expect(root, 1, {{40, 80}, {20, 20}});
  if (flex.children().back()->layout_bounds()->origin.y != (relative ? 75 : 90))
    throw std::runtime_error("baseline distribution survived a percentage cycle");
}
} // namespace

int main() {
  try {
    wrapped();
    percentage(false);
    percentage(true);
    for (bool reverse : {false, true})
      for (bool last : {false, true}) inline_axis(reverse, last);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

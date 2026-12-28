#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"
#include "flex_alignment_right.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void equal(float got, float expected) {
  if (!std::isfinite(got) || std::abs(got - expected) > .001f) {
    std::cerr << "expected " << expected << ", got " << got << '\n';
    throw std::runtime_error("CSS Flexbox geometry");
  }
}

void test_row(float width, ElementBuilder a, ElementBuilder b, float first, float second) {
  auto root = into_element(div().css_flex().size(width, 50).child(std::move(a)).child(std::move(b)));
  auto& row = dynamic_cast<FlexElement&>(*root);
  (void)row.layout({});
  const auto x = row.children()[0]->layout_bounds().value();
  const auto y = row.children()[1]->layout_bounds().value();
  equal(x.size.width, first);
  equal(y.origin.x, first);
  equal(y.size.width, second);
  equal(y.size.height, 50);
}

void distribution() {
  test_row(100, div().flex_grow(.5f), div().flex_grow(.25f), 50, 25);
  test_row(100, div().w(200).flex_shrink(.5f), div().flex_shrink(0), 150, 0);
  test_row(100, div().w(100), div().w(100).flex_shrink(4), 80, 20);
  test_row(100, div().w(80).flex_shrink(0), div().w(80), 80, 20);
  test_row(100, div().flex_grow(1).max_w(0), div().flex_grow(1), 0, 100);
  test_row(100, div().flex_item(parse_flex_item("flex:.25 1 0px").value()),
           div().flex_item(parse_flex_item("flex:.75 1 0px").value()).child(div().w(90)), 10, 90);
  test_row(100, div().flex_basis({FlexBasisKind::length, 0, 40, true}), div().flex_grow(1), 40, 60);
  auto root = into_element(div().css_flex({.direction=FlexFlow::column}).gap(2).size(4, 42)
      .child(div().size(4, 30).flex_shrink(1)).child(div().size(4, 20).flex_shrink(3)));
  const auto& flex = dynamic_cast<const FlexElement&>(*root);
  (void)root->layout({});
  equal(flex.children()[0]->layout_bounds()->size.height, 80.f/3);
  equal(flex.children()[1]->layout_bounds()->size.height, 40.f/3);
}

void wrapping() {
  auto style = parse_flex_style("flex-flow: row-reverse wrap-reverse; gap: 6px 4px; align-content: flex-start").value();
  auto root = into_element(div().css_flex(style).size(64, 80).p(2).border_1()
      .child(div().size(30, 20).flex_order(1))
      .child(div().size(30, 10)).child(div().size(30, 20)));
  auto& flex = dynamic_cast<FlexElement&>(*root);
  equal(flex.layout({}).size.width, 70);
  const auto children = flex.children();
  equal(children[0]->layout_bounds()->origin.y, 37);
  equal(children[1]->layout_bounds()->origin.y, 73);
  equal(children[1]->layout_bounds()->origin.x, 37);
  equal(children[2]->layout_bounds()->origin.x, 3);
  auto box = flex.box_style();
  box.preferred_size.width = 98;
  flex.set_box_style(box);
  (void)flex.layout({});
  equal(children[0]->layout_bounds()->origin.x, 3);
  equal(children[0]->layout_bounds()->origin.y, 63);
}

void percentage_wrap() {
  auto nested = div().css_flex({.direction=FlexFlow::column, .wrap=FlexWrap::wrap})
      .child(div().min_w(50).min_h(100)).child(div().min_w(50).min_h(100)).build();
  GridPlacement limits;
  limits.limits.max_height = GridItemLimit{0, 50};
  nested->set_grid_placement(limits);
  auto wrapper = std::make_unique<StyledElement>(Style{}, std::move(nested));
  auto* block = wrapper.get();
  limits = {};
  limits.limits.width_keyword = GridItemSizing::max_content;
  block->set_grid_placement(limits);
  FlexElement tree(FlexStyle{.align_items=FlexAlign::start});
  tree.append_child(std::move(wrapper));
  for (float height : {400.f, 200.f, 400.f}) {
    block->set_box_style(Style{}.with_preferred_size({0, height}));
    equal(tree.layout({}).size.width, height == 200 ? 100 : 50);
  }
}

void unresolved_cross_size() {
  auto item = div().w(16).build();
  item->set_grid_placement({.aspect_ratio=GridAspectRatio{2, 1}, .limits={.height=GridItemLimit{1, 50}}});
  FlexElement row(FlexStyle{});
  row.append_child(std::move(item));
  row.append_child(div().size(20, 20).build());
  equal(row.layout({}).size.height, 20);
  equal(row.children()[0]->layout_bounds()->size.height, 8);
}

void positioned() {
  auto style = parse_flex_style("justify-content: center; align-items:end").value();
  FlexItem auto_margin{.auto_margins={.left=true}};
  auto root = into_element(div().css_flex(style).size(100, 50)
      .child(div().size(10, 10)).child(div().size(25, 10).flex_item(auto_margin))
      .child(div().absolute().size(20, 10)));
  (void)root->layout({});
  const auto children = dynamic_cast<FlexElement&>(*root).children();
  equal(children[0]->layout_bounds()->origin.x, 0);
  equal(children[1]->layout_bounds()->origin.x, 75);
  equal(children[2]->layout_bounds()->origin.x, 40);
  equal(children[2]->layout_bounds()->origin.y, 40);
}
} // namespace

int main() {
  try {
    distribution();
    flex_alignment_checks::right_overflow();
    wrapping();
    percentage_wrap();
    unresolved_cross_size();
    positioned();
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

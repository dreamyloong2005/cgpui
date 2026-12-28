#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css_animation.hpp"

#include <iostream>

namespace {
using namespace cgpui;

int failures = 0;
void check(bool pass, std::string_view description) {
  if (pass) return;
  std::cerr << description << '\n';
  ++failures;
}

void bases() {
  const auto first = parse_flex_item("flex:1 1 calc(50% - 100px)").value();
  const auto second = parse_flex_item("flex:1 1 0").value();
  auto root = div().css_flex().size(100, 50).child(div().flex_item(first))
      .child(div().flex_item(second)).build();
  auto& flex = dynamic_cast<FlexElement&>(*root);
  const auto children = flex.children();
  (void)flex.layout({});
  check(children[0]->layout_bounds()->size.width == 50, "clamp negative calc before distributing free space");
  const auto mixed = parse_flex_item("flex:0 0 min(60%,120px)");
  check(mixed && mixed->basis.percentage, "retain unresolved min() in a typed basis");
  if (!mixed) return;
  children[0]->set_flex_item(*mixed);
  for (float width : {150.f, 300.f, 150.f}) {
    auto box = flex.box_style();
    box.preferred_size.width = width;
    flex.set_box_style(box);
    (void)flex.layout({});
    check(children[0]->layout_bounds()->size.width == (width == 150 ? 90 : 120), "re-evaluate basis");
  }
  auto column = div().css_flex({.direction=FlexFlow::column})
      .child(div().flex_item(*mixed).child(div().size(20, 145))).build();
  check(column->layout({}).size.height == 145, "an indefinite percentage flex basis uses content");
}

void gaps() {
  const auto style = parse_flex_style("gap:max(5px,20%) clamp(8px,10%,15px)");
  check(style.has_value(), "gap accepts length-percentage comparisons");
  if (!style) return;
  auto root = div().css_flex(*style).size(200, 60).child(div().size(10, 20))
      .child(div().size(10, 20)).build();
  auto& flex = dynamic_cast<FlexElement&>(*root);
  const auto second = flex.children()[1].get();
  (void)flex.layout({});
  check(second->layout_bounds()->origin.x == 25, "column gap resolves against inline size");
  auto column = *style;
  column.direction = FlexFlow::column;
  flex.set_css_style(column);
  (void)flex.layout({});
  check(second->layout_bounds()->origin.y == 32, "row gap resolves against block size");
  flex.set_gap(6);
  (void)flex.layout({});
  check(second->layout_bounds()->origin.y == 26, "set_gap discards any earlier expression");
}

void animations() {
  const auto mixed = interpolate_flex_css({"flex-basis", "min(60%,120px)", "40px"}, .5);
  check(mixed && *mixed == "calc(20px + (0.5 * min(60%, 120px)))" &&
        parse_flex_item("flex-basis:" + *mixed), "computed interpolation retains nonlinear terms");
  check(interpolate_flex_css({"column-gap", "0px", "20px"}, .5) == "10px", "interpolate gap length");
  check(interpolate_flex_css({"row-gap", "normal", "20px"}, .35) == "normal", "discrete normal gap");
  check(!interpolate_flex_css({"flex-grow", "1;flex-grow:50", "2"}, .5), "reject multiple declarations");
  check(!interpolate_flex_css({"flex-grow", "1!important", "2"}, .5), "reject priority as keyframe value");
}

} // namespace

int main() {
  bases();
  gaps();
  animations();
  return failures ? 1 : 0;
}

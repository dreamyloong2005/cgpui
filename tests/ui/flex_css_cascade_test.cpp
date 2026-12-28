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

void inheritance() {
  GridCssContext inherited{.viewport_width=300, .viewport_height=500};
  inherited.inherited_rtl = true;
  inherited.inherited_writing_mode = GridWritingMode::sideways_lr;
  inherited.inherited_text_orientation = GridTextOrientation::sideways;
  auto style = parse_flex_style("direction:inherit;writing-mode:unset;text-orientation:revert", inherited);
  check(style && style->rtl && style->sideways_text && style->writing_mode == FlexWritingMode::sideways_lr,
        "wide keywords use the inherited environment");
  style = parse_flex_style("", inherited);
  check(style && style->writing_mode == FlexWritingMode::sideways_lr, "sideways root writing mode");
  check(flex_css_value("direction:initial", "direction", inherited, true) == "ltr", "initial overrides context");
  check(flex_css_value("", "direction", inherited, true) == "rtl", "computed root inherits context");
  check(flex_css_value("", "direction", inherited) == "", "specified value does not synthesize a declaration");
  const FlexCssRule root[]{{"direction:inherit;writing-mode:inherit", inherited}};
  check(flex_computed_value(root, "direction") == "rtl" &&
        flex_computed_value(root, "writing-mode") == "sideways-lr", "root cascade context");
  GridCssContext viewport{.viewport_width=300, .viewport_height=500};
  FlexCssRule child[]{{"writing-mode:vertical-lr"}, {"flex-basis:10vi", viewport}};
  check(flex_computed_value(child, "flex-basis") == "50px", "logical unit inherits parent axes");
  child[1].declarations = "flex-basis:10vi;writing-mode:initial";
  check(flex_computed_value(child, "flex-basis") == "30px", "initial overrides parent axes");
  const FlexCssKeyframes keys{.property="flex-basis", .from="0px", .to="10vi", .parent="writing-mode:vertical-rl"};
  check(interpolate_flex_css(keys, .5, viewport) == "25px", "keyframe logical unit inherits parent axes");
}

void boxes() {
  const auto floated = "display:inline-flex;float:left";
  check(flex_css_value(floated, "display") == "inline-flex", "specified display before blockification");
  check(flex_css_value(floated, "display", {}, true) == "flex", "float blockification");
  const auto style = parse_flex_style(floated);
  check(style && !style->inline_flex, "typed container observes float blockification");
  check(!parse_flex_style("display:inline-flex;position:fixed")->inline_flex, "positioned blockification");
  const FlexCssRule abs[]{{"display:flex"}, {"display:inline-flex;position:absolute"}};
  check(flex_computed_value(abs, "display") == "flex" && flex_computed_value(abs, "min-width") == "0px",
        "out-of-flow children are not items");
  const FlexCssRule compat[]{{"display:flex"}, {"display:contents"}, {"display:-webkit-inline-box"}};
  check(flex_computed_value(compat, "display") == "-webkit-box", "blockify the legacy inline display");
  const FlexCssRule floated_item[]{{"display:flex"}, {floated}};
  check(flex_computed_value(floated_item, "min-width") == "auto", "floats do not take flex items out of flow");
  const FlexCssRule legacy[]{{"display:-webkit-box"}, {"display:inline-flex"}};
  check(flex_computed_value(legacy, "display") == "flex", "legacy flex item blockification");
  check(!parse_flex_style("float:top"), "invalid float keyword");
}

} // namespace

int main() {
  inheritance();
  boxes();
  return failures ? 1 : 0;
}

#include "cgpui/ui/element_grid.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void relayout(bool lanes) {
  GridCssContext css;
  css.profile = lanes ? GridCssProfile::lanes : GridCssProfile::non_lanes;
  const auto text = lanes ? "display:inline-grid-lanes;grid-template-columns:auto;gap:10px"
                          : "display:inline-grid;grid-template-columns:auto;gap:10px";
  GridElement root(parse_grid_template(text, css).value());
  for (int i = 0; i < 2; ++i)
    root.children().push_back(std::make_unique<StyledElement>(Style{.preferred_size={250, 250}}));
  auto& first = dynamic_cast<StyledElement&>(*root.child());
  const auto check = [&](float width, float height) {
    const auto actual = root.layout_grid({}).box.size;
    const auto second = root.children().back()->layout_bounds().value();
    if (actual.width != width || actual.height != height+260 || second.origin.y != height+10 ||
        first.layout_bounds()->size.width != width || first.layout_bounds()->size.height != height ||
        first.style_state().base.preferred_size.width != 250 || first.style_state().base.preferred_size.height != 250)
      throw std::runtime_error(lanes ? "stale lane sizing after inline mutation" : "stale grid item size");
  };
  check(250, 250);
  first.set_inline_style({.preferred_size=Size{300, 125}});
  check(300, 125);
  first.set_inline_style({.preferred_size=Size{350, 90}, .min_size=Size{0, 120}, .max_size=Size{305, 500}});
  check(305, 120);
  first.set_inline_style({});
  check(250, 250);
}
void container_padding() {
  GridElement root(GridTemplate::css(), {.base=Style{}.with_preferred_size({100, 90})});
  root.children().push_back(std::make_unique<StyledElement>(Style{}));
  const auto check = [&](float top, float height) {
    const auto box = root.layout_grid({}).box.size;
    const auto item = root.child()->layout_bounds().value();
    if (box.height != height || item.origin.y != top || item.size.height != 90 ||
        root.style_state().base.padding.top != 0 || root.layout({}).size.height != height)
      throw std::runtime_error("stale Grid container padding");
  };
  check(0, 90);
  root.set_inline_style({.padding=EdgeSizes{3, 0, 7, 0}});
  check(3, 100);
  root.set_inline_style({});
  check(0, 90);
}
} // namespace

int main() {
  try {
    relayout(true);
    relayout(false);
    container_padding();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

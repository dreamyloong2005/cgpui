#include "cgpui/ui/element_grid.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

// grid-definition/grid-repeat-max-width-001.html: intrinsic probing can
// change descendant bounds even when the item's outer size is unchanged.
void keyword_relayout() {
  GridElement root(parse_grid_template("display:grid;justify-content:start").value(),
                   {.base={.preferred_size={190, 0}}});
  Style style;
  style.max_size.width = 200;
  auto tracks = parse_grid_template(
      "display:grid;grid-template-columns:repeat(auto-fit,minmax(0px,100px))").value();
  auto child = std::make_unique<GridElement>(tracks, StyleState{.base=style});
  for (int i = 0; i < 2; ++i)
    child->children().push_back(std::make_unique<StyledElement>(Style{.preferred_size={100, 50}}));
  auto& inner = *child;
  root.children().push_back(std::move(child));
  auto check = [&](float width) {
    const auto actual = root.layout_grid({}).box.size;
    const auto bounds = inner.layout_bounds().value();
    const auto last = inner.children().back()->layout_bounds().value();
    if (actual.width != 190 || actual.height != 100 || bounds.size.width != width ||
        bounds.size.height != 100 || last.size.width != 100 || last.size.height != 50 ||
        last.origin.x != 0 || last.origin.y != 50)
      throw std::runtime_error("nested grid should keep two rows after keyword measurement");
  };
  check(190);
  tracks.inline_sizing = GridSizing::min_content;
  inner.set_grid_template(tracks);
  inner.set_grid_placement(parse_grid_placement("width:min-content").value());
  check(0);
  check(0);
  tracks.inline_sizing = GridSizing::automatic;
  inner.set_grid_template(tracks);
  inner.set_grid_placement({});
  check(190);
}
} // namespace

int main() {
  try {
    keyword_relayout();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

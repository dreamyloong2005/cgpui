#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

// An unbreakable minimum plus three words. The initial unconstrained
// probe fits on one line; flex shrink requires a new cross measurement.
class Words final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Words() : StyledElement(Style{}) {}
  float grid_min_content_width(DpiScale) const override { return 40; }
  LayoutOutput layout(LayoutInput input) const override {
    const float space = input.constraints.max_size.width;
    auto size = constrain_size({120, space < 80 ? 30.F : space < 120 ? 20.F : 10.F}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void definite_grid_row() {
  GridElement grid(GridTemplate::css(), {.base={.preferred_size={100, 0}}});
  auto flex = std::make_unique<FlexElement>(FlexStyle{});
  flex->append_child(std::make_unique<StyledElement>(Style{.preferred_size={10, 20}}));
  auto percent = std::make_unique<StyledElement>(Style{}.with_height_percent(50));
  auto& box = *percent;
  flex->append_child(std::move(percent));
  grid.children().push_back(std::move(flex));
  (void)grid.layout({});
  if (box.layout_bounds().value().size.height != 10)
    throw std::runtime_error("stretched grid item reused indefinite flex percentage basis");
}

void nested() {
  GridElement outer(GridTemplate::css(), {.base={.preferred_size={300, 0}}});
  auto flex = std::make_unique<FlexElement>(FlexDirection::row);
  auto& row = *flex;
  row.set_align_items(AlignItems::stretch);
  Style host;
  host.padding = edges(5);
  host.max_size.width = 90;
  row.set_box_style(host);
  auto inner = std::make_unique<GridElement>(parse_grid_template("display:grid;align-items:baseline").value());
  auto& label = *inner->children().emplace_back(std::make_unique<Words>());
  inner->set_flex_shrink(1);
  row.append_child(std::move(inner));
  outer.children().push_back(std::move(flex));
  const auto check = [&](float width, float height) {
    const auto used = outer.layout_grid({}).box.size;
    const auto size = row.layout_bounds().value().size;
    const auto word = label.layout_bounds().value();
    if (used.height != height || size.width != width || size.height != height ||
        word.origin.x != 5 || word.origin.y != 5 || word.size.height != height-10)
      throw std::runtime_error("nested baseline Grid retained pre-shrink height");
  };
  check(90, 30);
  host.max_size.width = 70;
  row.set_box_style(host);
  check(70, 40);
  host.max_size.width = 130;
  row.set_box_style(host);
  check(130, 20);
}

void line() {
  FlexElement row(FlexDirection::row);
  auto label = std::make_unique<Words>();
  label->set_flex_shrink(1);
  row.append_child(std::move(label));
  auto peer = std::make_unique<StyledElement>(Style{.preferred_size={10, 0}});
  peer->set_flex_shrink(0);
  row.append_child(std::move(peer));
  auto floating = std::make_unique<StyledElement>(Style{.preferred_size={200, 200}});
  floating->set_position(Position::absolute);
  row.append_child(std::move(floating));
  Style style;
  style.max_size.width = 80;
  row.set_box_style(style);
  if (row.layout({}).size.height != 30) throw std::runtime_error("wrong automatic cross size");
  row.set_align_items(AlignItems::stretch);
  if (row.layout({}).size.height != 30 || row.children()[1]->layout_bounds()->size.height != 30)
    throw std::runtime_error("sibling did not stretch to the remeasured line");
  style.preferred_size.height = 12;
  row.set_box_style(style);
  if (row.layout({}).size.height != 12 || row.children()[1]->layout_bounds()->size.height != 12)
    throw std::runtime_error("definite cross size was overridden");
}
} // namespace

int main() {
  try {
    line();
    nested();
    definite_grid_row();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

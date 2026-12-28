#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void check(const Element& item, float width, float height) {
  const auto bounds = item.layout_bounds();
  if (!bounds || bounds->size.width != width || bounds->size.height != height)
    throw std::runtime_error("incorrect stretched flex item or track");
}

void column_reflow() {
  FlexElement column(FlexDirection::column);
  Style host;
  host.preferred_size = {140, 80};
  host.padding = edges(5);
  column.set_box_style(host);
  auto grid = std::make_unique<GridElement>(parse_grid_template(
      "display:grid;grid-template-columns:50%;grid-template-rows:50%").value());
  grid->children().push_back(std::make_unique<StyledElement>(Style{}));
  grid->set_flex_grow(1);
  const auto& item = *grid;
  const auto& leaf = *grid->children().front();
  column.append_child(std::move(grid));
  (void)column.layout({});
  check(item, 0, 80); // Start remains the default for non-CSS stacks.
  column.set_align_items(AlignItems::stretch);
  (void)column.layout({});
  check(item, 140, 80);
  check(leaf, 70, 40);
  if (leaf.layout_bounds()->origin.x != 5 || leaf.layout_bounds()->origin.y != 5)
    throw std::runtime_error("lost content origin during flex item reflow");
  host.preferred_size = {96, 62};
  column.set_box_style(host);
  (void)column.layout({});
  check(item, 96, 62);
  check(leaf, 48, 31);
}

void row_sizes() {
  FlexElement row(FlexDirection::row);
  row.set_align_items(AlignItems::stretch);
  Style host;
  host.preferred_size = {180, 100};
  row.set_box_style(host);
  const auto add = [&](Style style, GridPlacement p = {}) -> const Element& {
    auto grid = std::make_unique<GridElement>(GridTemplate::css(), StyleState{.base = style});
    grid->set_grid_placement(std::move(p));
    row.append_child(std::move(grid));
    return *row.children().back();
  };
  Style style;
  style.preferred_size = {20, 24};
  const auto& fixed = add(style);
  style.preferred_size.height = 0;
  const auto& fill = add(style);
  const auto& zero = add(style, GridPlacement{.zeros = {.height = true}});
  const auto& margin = add(style, GridPlacement{.auto_margins = {.top = true}});
  style.max_size.height = 33;
  const auto& limited = add(style);
  style.percentage_size.height = 25;
  style.percentage_size.width = 25;
  const auto& percent = add(style);
  (void)row.layout({});
  check(fixed, 20, 24);
  check(fill, 20, 100);
  check(zero, 20, 0);
  check(margin, 20, 0);
  check(limited, 20, 33);
  check(percent, 45, 25);
}
} // namespace

int main() {
  try {
    column_reflow();
    row_sizes();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

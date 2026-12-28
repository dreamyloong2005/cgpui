#include "grid_test_support.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Align §5.4: content alignment adds used padding, not an offset
// of the flex container's own border box.
void first() {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.append_child(div().size(10, 10).build());
  auto root = grid().grid_template(parse_grid_template("grid:40px / 40px 40px;align-items:start").value())
      .child(div().size(30, 30).align_self(GridAlign::baseline)).child(std::move(child)).build();
  const auto check = [&](float line, float top) {
    (void)root->layout({});
    grid_test::expect(root, 1, {{40, 0}, {40, line}});
    const auto rect = flex.children().front()->layout_bounds().value();
    if (rect.origin.y != top || flex.block_baseline(false) != line || flex.box_style().padding.top)
      throw std::runtime_error("Flex baseline padding missing, stale or applied to the specified box");
  };
  check(10, 0);
  for (auto flow : {FlexFlow::row, FlexFlow::row_reverse}) {
    flex.set_css_style({.direction = flow, .align_content = FlexAlign::baseline});
    check(30, 20);
    flex.set_grid_placement(parse_grid_placement("padding-top:10%").value());
    check(30, 20);
    flex.set_css_style({.direction = flow});
    check(14, 4);
    flex.set_grid_placement(parse_grid_placement("align-content:first baseline").value());
    check(30, 20);
    for (auto column : {FlexFlow::column, FlexFlow::column_reverse}) {
      flex.set_css_style({.direction = column, .align_content = FlexAlign::baseline});
      check(10, 0);
    }
    flex.set_grid_placement({});
  }
}

void last() {
  auto peer = std::make_unique<FlexElement>(FlexStyle{});
  peer->set_box_style(Style{.padding = {.bottom = 20}});
  peer->append_child(div().size(10, 10).build());
  peer->set_grid_placement(parse_grid_placement("align-self:last baseline").value());
  auto child = std::make_unique<FlexElement>(FlexStyle{.align_content = FlexAlign::last_baseline});
  auto& flex = *child;
  flex.append_child(div().size(10, 10).build());
  auto root = grid().grid_template(parse_grid_template("grid:40px / 40px 40px;align-items:end").value())
      .child(std::move(peer)).child(std::move(child)).build();
  (void)root->layout({});
  grid_test::expect(root, 1, {{40, 10}, {40, 30}});
  if (flex.children().front()->layout_bounds()->origin.y != 10 || flex.block_baseline(true) != 10)
    throw std::runtime_error("last baseline padding was not at block-end");
  flex.set_grid_placement(parse_grid_placement("align-self:center").value());
  (void)root->layout({});
  grid_test::expect(root, 1, {{40, 15}, {40, 10}});
}

void vertical(bool rl) {
  const auto mode = rl ? FlexWritingMode::vertical_rl : FlexWritingMode::vertical_lr;
  auto child = std::make_unique<FlexElement>(FlexStyle{.align_content = FlexAlign::baseline,
                                                       .writing_mode = mode});
  auto& flex = *child;
  flex.append_child(div().size(10, 10).build());
  auto tracks = parse_grid_template("grid:40px / 40px 40px;align-items:start").value();
  tracks.writing_mode = rl ? GridWritingMode::vertical_rl : GridWritingMode::vertical_lr;
  auto root = grid().grid_template(tracks).child(div().size(30, 30).align_self(GridAlign::baseline))
      .child(std::move(child)).build();
  (void)root->layout({});
  // Synthesized central baselines at 15 and 5 give 10px of used padding.
  grid_test::expect(root, 1, {{rl ? 20.f : 0.f, 40}, {20, 40}});
  if (flex.children().front()->layout_bounds()->origin.x != (rl ? 20.f : 10.f))
    throw std::runtime_error("incorrect vertical baseline padding edge");
}
} // namespace

int main() {
  try {
    first();
    last();
    vertical(false);
    vertical(true);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "flex_block_ratio_cases.hpp"
#include "flex_float_cases.hpp"
#include "flex_intrinsic_base_cases.hpp"
#include "flex_intrinsic_contribution_cases.hpp"
#include "flex_intrinsic_fit_cases.hpp"
#include "flex_intrinsic_matrix_cases.hpp"
#include "flex_ratio_suggestion_cases.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
void minimum() {
  FlexElement root(FlexStyle{.column_gap=8});
  GridPlacement sizing;
  sizing.limits.width_keyword = GridItemSizing::min_content;
  root.set_grid_placement(sizing);
  for (int i = 0; i < 2; ++i) root.append_child(std::make_unique<ratio_cases::Words>());
  auto& first = *root.children()[0];
  first.set_flex_item({.shrink=0});
  if (root.layout({}).size.width != 138)
    throw std::runtime_error("non-shrinkable content basis plus shrinkable minimum and gap");
  first.set_flex_item({.shrink=0, .basis={FlexBasisKind::length, 0, 40, true}});
  if (root.layout({}).size.width != 88)
    throw std::runtime_error("cyclic percentage basis became a max-content minimum");
}

void shrink_to_fit() {
  auto atom = [] { return div().size(50, 20).flex_item({.float_left=true}); };
  auto make = [&] { return div().css_flex({.inline_flex=true}).flex_item({.float_left=true})
      .child(div().flex_shrink(0).child(atom()).child(atom())); };
  for (float available : {0.f, 75.f, 160.f}) {
    auto tree = div().css_flex().w(200).child(div().w(available).min_w(0).child(make())).build();
    (void)tree->layout({});
    auto& block = *dynamic_cast<FlexElement&>(*tree).children().front();
    const auto& row = dynamic_cast<const StyledElement&>(block).children().front();
    if (row->layout_bounds()->size.width != std::clamp(available, 50.f, 100.f))
      throw std::runtime_error("shrink-to-fit must see the containing block inline size");
  }
}

void ratio_only(FlexFlow direction) {
  FlexElement root(FlexStyle{.direction=direction, .align_items=FlexAlign::flex_start});
  root.set_box_style(Style{}.with_preferred_size({180, 0}));
  ImageAssetDescriptor asset{.id={1}, .logical_size={200, 100}};
  Style style;
  style.margin = {.right=40, .bottom=19};
  auto image = std::make_unique<ImageElement>(ImageElementKind::svg, image_source(asset),
                                              StyleState{.base=style});
  image->set_flex_item({.shrink=0, .svg_ratio_only=true});
  root.append_child(std::move(image));
  (void)root.layout({});
  const auto box = root.children().front()->layout_bounds().value();
  if (box.size.width != 140 || box.size.height != 70)
    throw std::runtime_error("inline margin belongs outside the ratio box");
}
} // namespace

int main() try {
  minimum();
  contribution_cases::run();
  intrinsic_matrix::run();
  intrinsic_base_cases::run();
  intrinsic_fit_cases::run();
  shrink_to_fit();
  float_cases::exclusion();
  ratio_cases::max_content();
  ratio_suggestions::run();
  for (auto axis : {FlexFlow::row, FlexFlow::column}) ratio_only(axis);
} catch (const std::exception& ex) {
  std::cerr << ex.what() << '\n';
  return 1;
}

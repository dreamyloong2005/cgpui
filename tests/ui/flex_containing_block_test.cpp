#include "cgpui/ui/element_builder_core.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void positioned(bool intermediary, bool local) {
  GridPlacement edges;
  edges.explicit_insets = {true, true, true, true};
  auto target = div().css_flex({}).size(26, 14).grid_placement({.relative_container=local})
      .child(div().absolute().grid_placement(edges));
  auto item = intermediary ? div().size(40, 20).p(2).child(std::move(target)) : std::move(target);
  auto root = div().css_flex({}).relative().size(120, 60).p(3).border_1()
      .child(div().w(15)).child(std::move(item)).build();
  (void)root->layout({});
  const auto* node = dynamic_cast<FlexElement&>(*root).children()[1].get();
  if (intermediary) node = dynamic_cast<const StyledElement&>(*node).children()[0].get();
  const auto& nested = dynamic_cast<const FlexElement&>(*node);
  const auto bounds = nested.children()[0]->layout_bounds().value();
  const float delta = intermediary ? 2.f : 0.f;
  if (bounds.origin.x != (local ? 19 + delta : 1) || bounds.origin.y != (local ? 4 + delta : 1) ||
      bounds.size.width != (local ? 26 : 126) || bounds.size.height != (local ? 14 : 66)) {
    std::cerr << intermediary << " " << local << ": " << bounds.origin.x << ' ' << bounds.origin.y
              << ' ' << bounds.size.width << ' ' << bounds.size.height << '\n';
    throw std::runtime_error("absolute descendant lost its positioned ancestor");
  }
}

void retained_baseline(bool wrapper) {
  auto content = div().size(50, 50).relative()
      .child(div().size(40, 40).flex_item({.inline_block=true}))
      .child(div().absolute().size(10, 10));
  auto item = wrapper ? div().size(50, 50).child(std::move(content)) : std::move(content);
  auto tree = div().css_flex({.align_items=FlexAlign::baseline}).w(100).border_1()
      .child(std::move(item)).child(div().size(50, 50)).build();
  auto& root = dynamic_cast<FlexElement&>(*tree);
  for (int i = 0; i < 3; ++i) {
    const auto size = root.layout({}).size;
    const auto box = root.children().front()->layout_bounds().value();
    if (size.height != 62 || box.origin.y != 11)
      throw std::runtime_error("inline baseline must use current in-flow geometry, not the prior frame");
    auto* block = dynamic_cast<StyledElement*>(root.children().front().get());
    if (wrapper) block = dynamic_cast<StyledElement*>(block->children().front().get());
    block->children().back()->set_inset({.top=100.f*i});
  }
}

void inline_margin() {
  auto root = div().css_flex({}).size(120, 80)
      .child(div().w(110).child(div().css_flex({.inline_flex=true}).mt(-40).ml(3)
          .child(div().size(37, 18)))).build();
  (void)root->layout({});
  const auto& item = *dynamic_cast<FlexElement&>(*root).children()[0];
  const auto box = dynamic_cast<const StyledElement&>(item).children()[0]->layout_bounds().value();
  if (box.size.width != 37 || box.size.height != 18 || box.origin.x != 3 || box.origin.y != -40) {
    std::cerr << box.origin.x << ' ' << box.origin.y << ' ' << box.size.width << ' ' << box.size.height << '\n';
    throw std::runtime_error("inline-flex automatic size must exclude external margins");
  }
}
} // namespace

int main() {
  try {
    retained_baseline(false);
    retained_baseline(true);
    inline_margin();
    for (bool block : {false, true})
      for (bool local : {false, true}) positioned(block, local);
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

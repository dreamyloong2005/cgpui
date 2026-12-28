#include "cgpui/ui/flex_scroll.hpp"
#include "flex_scroll_alignment_cases.hpp"
#include "flex_scroll_gutter_cases.hpp"
#include "flex_scroll_overflow_cases.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void check(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}

void padding_and_negative_content() {
  FlexElement root(FlexStyle{.align_items=FlexAlign::center});
  root.set_box_style(Style{.preferred_size={50, 50}, .padding={5, 0, 10, 0}, .border_width={2, 0, 8, 0}});
  root.append_child(std::make_unique<StyledElement>(Style{.preferred_size={50, 100}}));
  check(!flex_scroll_metrics(root), "measurement before layout");
  (void)root.layout({});
  root.offset_layout({33, -90});
  auto a = flex_scroll_metrics(root).value();
  check(a.client.height == 65 && a.scroll.height == 90 && a.max_offset.y == 25, "end padding");
  root.set_css_style({.align_items=FlexAlign::flex_end});
  (void)root.layout({});
  auto b = flex_scroll_metrics(root).value();
  check(b.scroll.height == 65 && b.min_offset.y == 0, "unreachable negative overflow");
}

void reversed() {
  FlexElement root(FlexStyle{.direction=FlexFlow::row_reverse, .column_gap=10});
  root.set_box_style(Style{.preferred_size={100, 100}});
  for (int i = 0; i < 3; ++i)
    root.append_child(std::make_unique<StyledElement>(Style{.min_size={110, 110}}));
  (void)root.layout({});
  auto a = flex_scroll_metrics(root).value();
  check(a.scroll.width == 350 && a.scroll.height == 110, "row-reverse content extent");
  check(a.min_offset.x == -250 && a.max_offset.x == 0 && a.max_offset.y == 10, "signed offsets");
  root.set_css_style({.wrap=FlexWrap::wrap_reverse, .row_gap=10});
  (void)root.layout({});
  auto b = flex_scroll_metrics(root).value();
  check(b.scroll.width == 110 && b.scroll.height == 350 && b.min_offset.y == -250, "wrap-reverse");
}

void nested_clip() {
  FlexElement root(FlexStyle{});
  root.set_box_style(Style{.preferred_size={100, 50}});
  auto block = std::make_unique<StyledElement>(Style{.preferred_size={100, 50}});
  block->children().push_back(std::make_unique<StyledElement>(Style{.preferred_size={150, 120}}));
  block->set_grid_placement({.scrollable_x=true, .scrollable_y=true});
  root.append_child(std::move(block));
  (void)root.layout({});
  check(flex_scroll_metrics(root)->scroll.width == 100, "nested scrollport clips propagated overflow");
  check(flex_scroll_metrics(*root.children()[0])->scroll.width == 150, "nested scroll extent");
}

void nowrap() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.set_box_style(Style{.preferred_size={100, 0}});
  auto block = std::make_unique<StyledElement>(Style{});
  block->set_grid_placement({.scrollable_x=true, .scrollable_y=true});
  for (int i = 0; i < 2; ++i) {
    auto box = std::make_unique<StyledElement>(Style{.min_size={55, 25}});
    box->set_flex_item({.inline_block=true});
    block->children().push_back(std::move(box));
  }
  auto* subject = block.get();
  root.append_child(std::move(block));
  (void)root.layout({});
  check(flex_scroll_metrics(*subject)->client.height == 50, "two wrapped lines");
  subject->set_flex_item({.nowrap=true});
  (void)root.layout({});
  auto metrics = flex_scroll_metrics(*subject).value();
  check(metrics.scroll.width == 110 && metrics.client.height == 25, "one overflowing nowrap line");
  check(flex_scroll_metrics(root)->scroll.width == 100, "nowrap child clips its overflow");
}

void clamped_baselines() {
  FlexElement root(FlexStyle{.align_items=FlexAlign::center, .inline_flex=true});
  root.set_box_style(Style{.preferred_size={40, 40}});
  root.append_child(std::make_unique<StyledElement>(Style{.preferred_size={10, 100}}));
  (void)root.layout({});
  check(root.block_baseline(false) == 70, "visible overflow baseline");
  root.set_grid_placement({.scrollable_y=true});
  (void)root.layout({});
  check(root.block_baseline(false) == 40 && root.block_baseline(true) == 40,
        "clip baseline to the scroll container border edge");
}

void quirks_height() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.set_box_style(Style{.preferred_size={100, 60}});
  auto target = std::make_unique<StyledElement>(Style{.percentage_size={.height=50.f}});
  auto* leaf = target.get();
  auto wrapper = std::make_unique<StyledElement>(Style{}, std::move(target));
  auto block = std::make_unique<StyledElement>(Style{}, std::move(wrapper));
  auto* item = block.get();
  item->set_flex_item({.grow=1});
  root.append_child(std::move(block));
  (void)root.layout({});
  check(leaf->layout_bounds()->size.height == 0, "standard auto block does not pass a percentage basis");
  item->set_flex_item({.grow=1, .quirks_percentage_height=true});
  (void)root.layout({});
  check(leaf->layout_bounds()->size.height == 30, "quirks percent skips an auto block");
  root.set_box_style(Style{.preferred_size={100, 0}});
  (void)root.layout({});
  check(leaf->layout_bounds()->size.height == 0, "quirks percent stops at an indefinite flex item");
}
} // namespace

int main() try {
  padding_and_negative_content();
  reversed();
  nested_clip();
  nowrap();
  clamped_baselines();
  quirks_height();
  scroll_cases::gutters();
  scroll_cases::automatic_height();
  scroll_cases::relative_overflow();
  scroll_cases::safe_distribution();
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}

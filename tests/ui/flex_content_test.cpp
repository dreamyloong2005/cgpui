#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/label_builder.hpp"
#include "cgpui/ui/paint.hpp"
#include "flex_content_cases.hpp"

#include <iostream>
#include <stdexcept>
namespace {
using namespace cgpui;
void require(bool result, const char* what) { if (!result) throw std::runtime_error(what); }

void order_and_collapse() {
  FlexElement root(FlexStyle{});
  root.append_child(div().size(20, 20).flex_order(1).bg(rgb(0, 255, 0)).build());
  root.append_child(div().size(20, 20).bg(rgb(255, 0, 0)).build());
  auto* first = root.children().front().get();
  auto* second = root.children().back().get();
  first->assign_id({42});
  second->assign_id({43});
  first->set_inset({.left=-20});
  (void)root.layout({});
  require(root.children()[0].get() == first, "order must not mutate the source tree");
  PaintList paint;
  root.paint(paint);
  require(paint.commands().size() == 2 && paint.commands().back().solid_rect.color.g == 1,
          "order must affect paint order");
  require(root.hit_test({10, 10}).value == 42, "hit test must reverse paint order");
  first->set_flex_item({.order=1, .collapsed=true});
  require(root.layout({}).size.width == 20, "collapse must remove the intrinsic width");
  PaintList reduced;
  root.paint(reduced);
  require(reduced.commands().size() == 1 && root.hit_test({10, 10}).value == 43,
          "collapsed item must not mask the remaining item");
}

void text_runs() {
  FlexElement root(FlexStyle{});
  root.append_text(" \t\r\n\f");
  require(root.children().empty(), "whitespace-only run became a flex item");
  root.append_text("abc ");
  root.append_text(" de");
  root.append_child(div().w(1).build());
  root.append_text("fg");
  require(root.children().size() == 3 && !root.remove_child(3), "run boundaries");
  require(root.remove_child(1) != nullptr && root.children().size() == 1, "rejoin anonymous runs");
  require(dynamic_cast<LabelElement&>(*root.children()[0]).text() == "abc defg", "text after removal");
  require(label("a").build()->flex_item().shrink == 1, "widget CSS initial shrink");
  require(label("b").style(Style{}.with_flex_shrink(0)).build()->flex_item().shrink == 0,
          "widget explicit shrink overrides initial value");
}

void narrow_column() {
  struct Word final : StyledElement, GridIntrinsicMeasurement {
    Word() : StyledElement(Style{}) {}
    float grid_min_content_width(DpiScale) const override { return 23; }
    LayoutOutput layout(LayoutInput input) const override {
      return {.size=constrain_size({48, 10}, input.constraints)};
    }
  };
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .align_items=FlexAlign::flex_start});
  root.set_box_style(Style{}.with_preferred_size({4, 0}));
  root.append_child(std::make_unique<Word>());
  (void)root.layout({});
  require(root.children()[0]->layout_bounds()->size.width == 23, "auto cross-size fit-content minimum");
  root.children()[0]->set_flex_item({.align_self=FlexAlign::stretch});
  (void)root.layout({});
  require(root.children()[0]->layout_bounds()->size.width == 4, "stretch must override fit-content");
}

void baseline_export() {
  auto column = div().css_flex({.direction=FlexFlow::column}).w(200).child(
      div().child(div().css_flex({}).child(div().size(20, 10)))).build();
  (void)column->layout({});
  const auto& wrapper = dynamic_cast<const FlexElement&>(*column).children()[0];
  const auto& inner = dynamic_cast<const StyledElement&>(*wrapper).children()[0];
  require(inner->layout_bounds()->size.width == 200, "nested flex must fill the stretched block");
  auto root = div().css_flex({.direction=FlexFlow::row_reverse}).border_1().p(2)
      .child(div().child(div().size(10, 10).flex_item({.inline_block=true})))
      .child(div().child(div().size(30, 30).flex_item({.inline_block=true}))).build();
  auto& flex = dynamic_cast<FlexElement&>(*root);
  (void)flex.layout({});
  require(flex.block_baseline(false) == 33 && flex.block_baseline(true) == 13,
          "export line boxes in logical order and include container decoration once");
}
} // namespace
int main() {
  try {
    order_and_collapse();
    text_runs();
    flex_content_cases::run();
    narrow_column();
    baseline_export();
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

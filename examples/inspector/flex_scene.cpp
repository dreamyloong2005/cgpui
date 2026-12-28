#include "flex_scene.hpp"

#include "cgpui/prelude.hpp"

namespace inspector {
using namespace cgpui;
namespace {
ElementBuilder tile(std::string_view name, Color fill, float width, float height = 92) {
  return div().bg(fill).rounded(6).size(width, height).p(8).overflow_hidden()
      .flex_item({.border_box = true})
      .child(label(name).font_size(14).foreground(rgb(237, 245, 255)).build());
}
} // namespace

FlexScene::FlexScene(bool reverse) : reverse_(reverse) {}

AnyElement FlexScene::render(ViewContext& context) {
  // At 400 x 240 the first line splits its free space between two auto
  // margins. On the next line the same justification distributes it as gaps.
  return div().key("flex").css_flex({
      .direction = reverse_ ? FlexFlow::row_reverse : FlexFlow::row,
      .wrap = reverse_ ? FlexWrap::wrap_reverse : FlexWrap::wrap,
      .justify_content = FlexAlign::space_between, .align_items = FlexAlign::center,
      .row_gap = 12, .column_gap = 10})
      .flex_item({.border_box = true}).size(context.viewport_size).p(12).bg(rgb(16, 25, 42))
      .child(div().key("review").css_flex({
          .direction = reverse_ ? FlexFlow::column_reverse : FlexFlow::column,
          .justify_content = FlexAlign::space_between, .row_gap = 6})
          .flex_item({.border_box = true}).size(108, 92).p(8).bg(rgb(31, 52, 80)).rounded(6).overflow_hidden()
          .child(tile("Review", rgb(29, 105, 105), 92, 34))
          .child(tile("Checks", rgb(39, 77, 101), 92, 34)))
      .child(tile("Draft", rgb(49, 67, 104), 96)
          .flex_item({.order = -1, .auto_margins = {.left = true, .right = true}, .border_box = true}))
      .child(tile("Publish", rgb(63, 76, 141), 112))
      .child(tile("Notes", rgb(82, 66, 128), 108).flex_order(2))
      .child(tile("Assets", rgb(43, 84, 110), 100))
      .child(tile("Docs", rgb(47, 98, 93), 112))
      .build();
}

void FlexScene::paint(PaintList&, Size) {}
} // namespace inspector

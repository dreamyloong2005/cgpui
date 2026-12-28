#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <iostream>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0,128,0);

Rect ink(const GridElement& node, const GridFragmentFlow& f, GridFragmentContext ctx, std::size_t i) {
  PaintList list;
  const auto result = paint_grid_fragment_background(node, f, ctx, i, list);
  if (!result || list.commands().size() != 1 || !list.commands()[0].clip_rect)
    throw std::runtime_error("expected one root background");
  return grid_wpt::clipped_fill(list.commands().front());
}

void trailing() {
  const auto tree = div().css_grid().w(20).pb(10).bg(green).child(div().h(100)).build();
  const auto& node = grid_test::grid_node(tree);
  GridFragmentContext ctx{100};
  for (auto cap : {110,103}) {
    if (cap < 110) ctx.clip_extent = cap;
    const auto f = layout_grid_fragment_flow(node, {}, ctx).value();
    if (f.page_count != 2 || f.slices.size() != 1 || f.slices[0].offset ||
        f.content_extent != 110 || f.overflow_extent != cap || f.decoration_end != 110 ||
        ink(node, f, ctx, 0).size.height != 100 || ink(node, f, ctx, 1).size.height != cap-100)
      throw std::runtime_error("lost a page containing just the root end decoration");
  }
}

void extreme() {
  const auto tree = div().css_grid().w(20).pt(1).border_width({.bottom=4294967295.F}).child(div()).build();
  const auto& node = grid_test::grid_node(tree);
  GridFragmentContext ctx{100};
  if (layout_grid_fragment_flow(node, {}, ctx)) throw std::runtime_error("unbounded end border");
  ctx.clip_extent = 100;
  const auto f = layout_grid_fragment_flow(node, {}, ctx).value();
  if (f.page_count != 1 || f.overflow_extent != 100) throw std::runtime_error("clipped end border");
}

void inline_reverse() {
  auto tree = div().grid_template(parse_grid_template("grid:20px / 150px;direction:rtl").value())
      .pr(8).pl(5).border_width({.right=2,.left=3}).bg(green).child(div()).build();
  const auto& node = grid_test::grid_node(tree);
  const GridFragmentContext ctx{100, {}, GridFragmentainer::page, true};
  const auto f = layout_grid_fragment_flow(node, {}, ctx).value();
  if (f.page_count != 2 || f.content_extent != 168 || f.overflow_extent != 168 ||
      f.slices.size() != 2 || f.slices[0].offset != 10 || f.slices[0].clip.size.width != 90 ||
      f.slices[1].offset || f.slices[1].clip.origin.x != 8 || f.slices[1].clip.size.width != 60 ||
      ink(node, f, ctx, 0).origin.x != 68 || ink(node, f, ctx, 1).size.width != 68)
    throw std::runtime_error("reversed fragment axis: " + std::to_string(f.content_extent) +
        " outer " + std::to_string(f.continuous.box.size.width) +
        " origin " + std::to_string(f.continuous.content.origin.x) + " width " +
        std::to_string(f.continuous.content.size.width) + " offset " + std::to_string(f.slices[0].offset) +
        " first " + std::to_string(f.slices[0].clip.size.width));
}

void partial() {
  auto tree = div().css_grid().w(20).pt(7).pb(3).bg(green).child(div().h(50)).build();
  const auto& node = grid_test::grid_node(tree);
  for (float remaining : {60, 55, 30}) {
    const GridFragmentContext ctx{100, remaining};
    const auto f = layout_grid_fragment_flow(node, {}, ctx).value();
    const bool defer = remaining < 60;
    if (f.page_count != (defer ? 2 : 1) || f.slices.size() != 1 ||
        f.slices.front().offset != (defer ? 7 : 47) || f.decoration_start != (defer ? 100 : 40) ||
        f.content_extent != (defer ? remaining+60 : 60) || ink(node, f, ctx, defer).size.height != 60)
      throw std::runtime_error("deferring a decorated Grid dropped the leading edges");
  }
}
} // namespace

int main() {
  try {
    trailing();
    extreme();
    inline_reverse();
    partial();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

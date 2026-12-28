#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0);

void partial() {
  const auto tree = div().css_grid().w(20).bg(green)
      .child(div().h(250).bg(rgb(255, 0, 0))).build();
  const auto& root = grid_test::grid_node(tree);
  GridFragmentContext ctx{100, 60.F};
  ctx.clip_extent = 85;
  const auto f = layout_grid_fragment_flow(root, {}, ctx).value();
  if (f.content_extent != 250 || f.overflow_extent != 85 || f.page_count != 2 || f.slices.size() != 2 ||
      f.slices[0].offset != 40 || f.slices[0].clip.size.height != 60 ||
      f.slices[1].clip.origin.y != 60 || f.slices[1].clip.size.height != 25)
    throw std::runtime_error("host clip was not measured from the available position");
  for (std::size_t i = 0; i < f.page_count; ++i) {
    PaintList ink;
    if (!paint_grid_fragment_background(root, f, ctx, i, ink) || ink.commands().size() != 1)
      throw std::runtime_error("a fragmented background included descendant paint");
    const auto& cmd = ink.commands().front();
    const auto r = grid_wpt::clipped_fill(cmd);
    if (cmd.solid_rect.color.r || cmd.solid_rect.rect.size.height != 250 ||
        r.origin.y != (i ? 100 : 40) || r.size.height != (i ? 25 : 60))
      throw std::runtime_error("expected the joined background under the ancestor clip");
  }
  if (root.layout_bounds()->size.height != 250) throw std::runtime_error("paint resized the source");
  ctx.clip_extent.reset();
  if (layout_grid_fragment_flow(root, {}, ctx)->overflow_extent != 250)
    throw std::runtime_error("stale host clip");
}

void deferral() {
  const auto tree = grid().w(20).grid_template(parse_grid_template("grid-template-rows:70px").value())
      .bg(green).child(div().h(200)).build();
  const auto& root = grid_test::grid_node(tree);
  const GridFragmentContext ctx{100, 45.F};
  const auto f = layout_grid_fragment_flow(root, {}, ctx).value();
  if (f.page_count != 3 || f.decoration_start != 100 || f.decoration_end != 170)
    throw std::runtime_error("deferral or overflow enlarged a fixed root");
  PaintList list;
  for (std::size_t i : {0,2}) {
    if (!paint_grid_fragment_background(root, f, ctx, i, list) || !list.commands().empty())
      throw std::runtime_error("background escaped onto a deferred or overflow-only page");
  }
  if (paint_grid_fragment_background(root, f, ctx, 3, list))
    throw std::runtime_error("accepted nonexistent page");
}

void invalid() {
  const auto tree = div().css_grid().w(20).child(div().h(7000000)).build();
  const auto& root = grid_test::grid_node(tree);
  GridFragmentContext ctx{100};
  for (auto cap : {-1.F, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
    ctx.clip_extent = cap;
    if (layout_grid_fragment_flow(root, {}, ctx)) throw std::runtime_error("accepted invalid clip");
  }
  for (auto cap : {0.F, 55.F}) {
    ctx.clip_extent = cap;
    const auto f = layout_grid_fragment_flow(root, {}, ctx).value();
    if (f.overflow_extent != cap || f.page_count != (cap ? 1 : 0) || f.slices.size() != f.page_count)
      throw std::runtime_error("a discarded fragment consumed the page budget");
  }
}
} // namespace

int main() {
  try {
    partial();
    deferral();
    invalid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

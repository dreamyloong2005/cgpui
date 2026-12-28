#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <iostream>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0), red = rgb(255, 0, 0);
constexpr GridFragmentContext columns{100, {}, GridFragmentainer::column};

// The third line is not transparent: clipping the whole item to the
// remaining background, or replaying the child to fill a gap, must fail.
auto lines() {
  return div().bg(green)
      .child(div().size(50,50).flex_item({.inline_block=true}))
      .child(div().size(50,100).flex_item({.inline_block=true}))
      .child(div().size(50,100).flex_item({.inline_block=true}).bg(red));
}

void check(AnyElement tree, float box, bool clip = false) {
  const auto& root = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(root, {}, columns).value();
  const auto& s = flow.slices;
  const auto& fills = flow.background_fills;
  const auto pages = clip && box == 200 ? 2u : 3u;
  if (flow.content_extent != box || flow.overflow_extent != (clip ? box : 300) ||
      flow.page_count != pages || s.size() != pages || s[0].clip.size.height != 50 ||
      s[1].clip.size.height != 100 || (pages == 3 && s[2].clip.size.height != (clip ? box-200 : 100)))
    throw std::runtime_error("expected box " + std::to_string(box) + (clip ? " clipped" : " visible") +
        ", got " + std::to_string(flow.content_extent) + " overflow " + std::to_string(flow.overflow_extent) +
        " pages " + std::to_string(flow.page_count) + " slices " + std::to_string(s.size()));
  if (fills.size() != 1 || fills[0].offset != 50 || fills[0].extent != 50 || fills[0].slice_index)
    throw std::runtime_error("missing background between first line and column edge");
  for (std::size_t i = 0; i < pages; ++i) {
    PaintList list;
    if (!paint_grid_fragment_slice(root, s[i], list)) throw std::runtime_error("invalid slice");
    float background = 0, ink = 0;
    for (const auto& cmd : list.commands()) {
      if (!cmd.clip_rect || cmd.kind != PaintCommandKind::solid_rect)
        throw std::runtime_error("expected clipped rectangles");
      const auto r = grid_wpt::clipped_fill(cmd);
      if (!r.size.height || !r.size.width) continue;
      if (r.size.width != 50 || r.origin.y != s[i].clip.origin.y)
        throw std::runtime_error("decoration offset reached descendants");
      if (cmd.solid_rect.color.r) ink += r.size.height;
      else if (ink) throw std::runtime_error("decoration obscured child");
      else background += r.size.height;
    }
    if (background != (i == 0 ? 50 : i == 1 ? 100 : box-200) ||
        ink != (i == 2 ? (clip ? box-200 : 100) : 0))
      throw std::runtime_error("decoration and descendants used the same termination edge");
  }
  grid_test::expect(tree, 0, {{0,0},{50,box}});
}

void fixed() {
  for (int height : {200,225,250}) {
    const auto track = parse_grid_template("grid-template-rows:" + std::to_string(height) + "px").value();
    check(grid().w(50).grid_template(track).child(lines()).build(), height);
    check(div().css_grid().w(50).child(lines().h(height)).build(), height);
    check(div().css_grid().w(50).child(lines().max_h(height)).build(), height);
    check(grid().w(50).grid_template(track)
        .child(lines().grid_placement(parse_grid_placement("overflow-y:clip").value())).build(), height, true);
  }
}
} // namespace

int main() {
  try {
    fixed();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

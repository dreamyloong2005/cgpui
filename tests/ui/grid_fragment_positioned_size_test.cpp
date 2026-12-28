#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Two avoid blocks make the area grow from 70 to 100 in columns.
// The positioned sibling must use that final size, not the original
// source height or the room left after subtracting insets.
void grow(std::string css, float source, float destination, float position) {
  const auto spec = parse_grid_template("grid:50px auto / 50px").value();
  const auto p = parse_grid_placement("grid-row:2/3;left:0;width:50px;" + css).value();
  auto tree = grid().relative().grid_template(spec).w(50)
      .child(div().row_start(2)
          .child(div().h(20).grid_breaks({.inside=GridBreak::avoid}))
          .child(div().h(50).grid_breaks({.inside=GridBreak::avoid})))
      .child(div().absolute().grid_placement(p).bg(rgb(0, 128, 0))).build();
  const auto& node = grid_test::grid_node(tree);
  for (float page : {100.F, 200.F, 100.F}) {
    const auto f = layout_grid_fragment_flow(node, {}, {page, {}, GridFragmentainer::column}).value();
    const auto bounds = node.children()[1]->layout_bounds().value();
    if (bounds.size.height != source || f.content_extent != (page == 100 ? 150 : 120) ||
        f.overflow_extent != f.content_extent || f.continuous.rows.sizes.at(1) != 70)
      throw std::runtime_error(css + ": wrong continuous size or flow extent");
    float cursor = page == 100 ? position : bounds.origin.y;
    const auto expected = cursor + (page == 100 ? destination : source);
    float used = 0;
    for (const auto& s : f.slices) {
      if (s.child_index != 1) continue;
      if (s.clip.origin.y != bounds.origin.y + used || s.page_index * page + s.offset != cursor)
        throw std::runtime_error(css + ": noncontiguous or misplaced source");
      cursor += s.clip.size.height;
      used += s.clip.size.height;
    }
    for (const auto& fill : f.background_fills) {
      if (f.slices.at(fill.slice_index).child_index != 1) continue;
      if (fill.offset + fill.page_index * page != cursor)
        throw std::runtime_error(css + ": noncontiguous background growth");
      cursor += fill.extent;
    }
    if (cursor != expected || used != std::min(source, destination))
      throw std::runtime_error(css + ": expected end " + std::to_string(expected) +
                               ", got " + std::to_string(cursor));
  }
}
} // namespace

int main() {
  try {
    grow("top:10px;height:50%", 35, 50, 60);
    grow("bottom:10%;height:50%", 35, 50, 90);
    grow("top:0;bottom:0;height:50%;margin-block:auto", 35, 50, 75);
    grow("top:0;height:80px;max-height:50%", 35, 50, 50);
    grow("top:0;height:10px;min-height:60%", 42, 60, 50);
    grow("top:0;bottom:0;height:min-content", 0, 0, 50);
    grow("top:0;bottom:0;margin-block:auto", 70, 100, 50);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

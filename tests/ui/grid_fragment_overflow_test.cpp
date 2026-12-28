#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridFragmentFlow paginate(const AnyElement& root, GridFragmentContext context) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, context);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void parallel() {
  // The next row starts in parallel with the excess of the first item.
  for (bool force : {false, true}) {
    auto root = grid().grid_template(parse_grid_template("grid:50px 20px / 25px").value())
        .child(div().h(210))
        .child(div().grid_breaks({.before=force ? GridBreak::column : GridBreak::automatic})).build();
    const auto flow = paginate(root, {100, 80.F, GridFragmentainer::column});
    const auto& s = flow.slices;
    if (flow.content_extent != (force ? 100 : 70) || flow.overflow_extent != 210 ||
        flow.page_count != 3 || s.size() != 4 || s[0].offset != 20 || s[0].clip.size.height != 80 ||
        s[0].forced_after || s[1].page_index != 1 || s[1].offset || s[1].clip.origin.y != 80 ||
        s[1].clip.size.height != 100 || s[2].page_index != 2 || s[2].clip.origin.y != 180 ||
        s[2].clip.size.height != 30 || s[3].page_index != (force ? 1 : 0) || s[3].offset != (force ? 0 : 70))
      throw std::runtime_error("an overflowing item moved the next row or borrowed its break");
  }
}

void reversed() {
  auto root = grid().grid_template(parse_grid_template("grid:25px / 50px;direction:rtl").value())
      .child(div().w(130)).build();
  const auto flow = paginate(root, {100, {}, GridFragmentainer::page, true});
  const auto& s = flow.slices;
  if (s.size() != 2 || s[0].clip.origin.x != -50 || s[0].clip.size.width != 100 ||
      s[1].clip.origin.x != -80 || s[1].clip.size.width != 30 || s[1].page_index != 1 ||
      flow.content_extent != 50 || flow.overflow_extent != 130)
    throw std::runtime_error("logical end overflow in a reversed column was not clipped in source order");
}

void span() {
  auto root = grid().grid_template(parse_grid_template("grid:30px 20px / 25px;row-gap:10px").value())
      .child(div().row_start(1).row_span(2).h(160))
      .child(div().row_start(2).grid_breaks({.before=GridBreak::page})).build();
  const auto flow = paginate(root, {100});
  const auto& s = flow.slices;
  if (flow.content_extent != 120 || flow.overflow_extent != 230 || flow.page_count != 3 ||
      s.size() != 4 || s[0].clip.size.height != 30 || !s[0].forced_after ||
      s[1].clip.origin.y != 30 || s[1].clip.size.height != 100 ||
      s[2].clip.origin.y != 130 || s[2].clip.size.height != 30 || s[3].page_index != 1)
    throw std::runtime_error("a spanning item lost content to a broken gutter or its area end");
}
} // namespace

int main() {
  try {
    parallel();
    reversed();
    span();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

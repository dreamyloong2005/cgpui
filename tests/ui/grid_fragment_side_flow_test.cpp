#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;

GridFragmentFlow pages(const AnyElement& root, GridFragmentContext context = {100}) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, context);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void nested(bool deep) {
  // The item starts on the second page (verso). It has its own RTL
  // direction, but must use the page progression of the outer flow.
  auto inner = grid().grid_template(parse_grid_template("grid:15px 25px / 20px;direction:rtl").value())
      .row_start(2).col_start(1).grid_breaks({.before=B::page})
      .child(div().row_start(1));
  auto next = deep ? grid().grid_template(parse_grid_template("grid:25px / 20px").value()) : div();
  inner = std::move(inner).child(std::move(next).row_start(2).grid_breaks({.before=B::left}));
  auto root = grid().grid_template(parse_grid_template("grid:20px auto 10px / 20px 20px").value())
      .child(std::move(inner)).child(div().row_start(2).col_start(2).h(40))
      .child(div().row_start(3).col_start(1)).build();
  const auto flow = pages(root);
  const auto& s = flow.slices;
  if (flow.page_count != 4 || flow.content_extent != 335 || s.size() != 4 ||
      s[0].page_index != 1 || s[1].page_index != 3 || s[1].offset ||
      s[2].page_index != 1 || s[2].clip.size.height != 40 ||
      s[3].page_index != 3 || s[3].offset != 25)
    throw std::runtime_error("side break within an item did not keep its parallel flow");
}

void projected(bool deep) {
  auto inner = grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
      .row_span(2).col_start(1).child(div().row_start(1));
  auto next = deep ? grid().grid_template(parse_grid_template("grid:25px / 20px").value()) : div();
  inner = std::move(inner).child(std::move(next).row_start(2));
  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px").value())
      .child(std::move(inner))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=B::recto})).build();
  const auto flow = pages(root);
  const auto& s = flow.slices;
  if (flow.page_count != 3 || flow.content_extent != 220 || flow.overflow_extent != 225 ||
      s.size() != 3 || s[0].clip.size.height != 15 || s[1].page_index != 2 ||
      s[1].clip.size.height != 25 || s[2].page_index != 2)
    throw std::runtime_error("projected continuation used the intervening blank page");
}

void propagate() {
  auto inner = grid().grid_template(parse_grid_template("grid:subgrid / repeat(3,10px)").value())
      .row_start(2).col_start(2)
      .child(div().grid_breaks({.before=B::left})).child(div().grid_breaks({.before=B::right}))
      .child(div().grid_breaks({.before=B::left}));
  auto root = grid().grid_template(parse_grid_template("grid:0px 20px / 30px 30px").value())
      .child(div().row_start(2).col_start(1).grid_breaks({.before=B::right}))
      .child(std::move(inner)).build();
  const auto flow = pages(root);
  if (grid_page_sides(flow.continuous).at(1) != B::left || flow.page_count != 2 ||
      flow.content_extent != 120 || flow.slices.front().page_index != 1)
    throw std::runtime_error("nested order or repeated side lost across a zero track");
}

} // namespace

int main() {
  try {
    for (bool deep : {false,true}) {
      nested(deep);
      projected(deep);
    }
    propagate();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

auto tree(bool fixed) {
  return grid().grid_template(parse_grid_template("grid:auto 10px / 40px 20px").value())
      .child(grid().grid_template(parse_grid_template(
          fixed ? "grid:40px 10px / 20px 20px" : "grid:auto 10px / 20px 20px").value())
          .child(grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
              .child(div().row_start(2).grid_breaks({.before=GridBreak::page})))
          .child(div().h(40)).child(div().h(10)))
      .child(div().h(50)).child(div().h(10));
}

void deep(bool fixed) {
  using Path = std::vector<std::size_t>;
  const auto root = tree(fixed).build();
  auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100});
  if (!flow) throw std::runtime_error(flow.error().message);
  if (flow->page_count != 2 || flow->content_extent != (fixed ? 60 : 145) ||
      flow->overflow_extent != (fixed ? 125 : 145))
    throw std::runtime_error("third-level break lost or fixed-track overflow resized an ancestor");
  const auto& s = flow->slices;
  if (s.size() != 6 || s[0].child_index || s[0].descendants != Path{0} || s[0].page_index ||
      s[0].offset || !s[0].forced_after || s[0].clip.size.height != 15 || s[1].child_index ||
      s[1].descendants != Path{0} || s[1].page_index != 1 || s[1].offset || s[1].forced_after ||
      s[1].clip.origin.y != 15 || s[1].clip.size.height != 25)
    throw std::runtime_error("third-level source path or fragment geometry mismatch");
  if (s[2].child_index || s[2].descendants != Path{1} || s[2].page_index || s[2].offset ||
      s[2].clip.size.height != 40 || s[3].child_index || s[3].descendants != Path{2} ||
      s[3].page_index != (fixed ? 0 : 1) || s[3].offset != (fixed ? 40 : 25) ||
      s[4].child_index != 1 || !s[4].descendants.empty() || s[4].page_index || s[4].offset ||
      s[4].clip.size.height != 50 || s[5].child_index != 2 || !s[5].descendants.empty() ||
      s[5].page_index != (fixed ? 0 : 1) || s[5].offset != (fixed ? 50 : 35))
    throw std::runtime_error("sibling flows did not resume independently");
  const auto columns = layout_grid_fragment_flow(grid_node(root), {}, {100, {}, GridFragmentainer::column}).value();
  if (columns.slices.size() != 5 || columns.page_count != 1 || columns.content_extent != 60)
    throw std::runtime_error("grandchild page break affected columns");
  const auto& mid = grid_node(grid_node(root).children()[0]);
  const auto& leaf = grid_node(mid.children()[0]).children()[0];
  auto placement = leaf->grid_placement();
  placement.breaks = {};
  leaf->set_grid_placement(placement);
  if (layout_grid_fragment_flow(grid_node(root), {}, {100}).value().page_count != 1)
    throw std::runtime_error("stale grandchild break reused across relayout");
}

void translated() {
  const auto root = grid().grid_template(parse_grid_template("grid:10px auto 5px / 60px").value())
      .child(tree(false).row_start(2)).child(div().h(5).row_start(3)).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  const auto& s = flow.slices;
  if (s.size() != 7 || s[0].descendants != std::vector<std::size_t>{0, 0} ||
      s[0].clip.origin.y != 10 || s[0].offset != 10 || s[1].clip.origin.y != 25 ||
      s[6].page_index != 1 || s[6].offset != 45 || flow.content_extent != 150)
    throw std::runtime_error("fourth-level clip not in continuous root coordinates");
}

void nested_span() {
  const auto root = grid().grid_template(parse_grid_template("grid:40px / 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
          .child(grid().grid_template(parse_grid_template("grid:40px / 20px").value()).row_span(2))).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  if (flow.slices.size() != 1 || flow.slices.front().clip.size.height != 40 || flow.content_extent != 40)
    throw std::runtime_error("nested spanning item did not cover its complete area");
}

void orthogonal() {
  const auto root = grid().grid_template(parse_grid_template("grid:40px / 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px / 40px;writing-mode:vertical-lr").value())
          .child(grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
              .child(div().row_start(2).grid_breaks({.before=GridBreak::page})))).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  if (flow.slices.size() != 2 || flow.slices[0].clip.size.height != 15 ||
      flow.slices[1].clip.origin.y != 15 || flow.overflow_extent != 125 || flow.content_extent != 40)
    throw std::runtime_error("physical fragmentation axis not preserved across nested writing-mode changes");
}
} // namespace

int main() {
  try {
    deep(false);
    deep(true);
    translated();
    nested_span();
    orthogonal();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

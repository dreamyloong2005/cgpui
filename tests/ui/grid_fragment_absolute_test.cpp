#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void split() {
  auto root = grid().size(50,200).grid_template(parse_grid_template("grid-template-rows:50px 150px").value())
      .child(div().absolute().size(50,150).row_start(1).row_end(3).align_self(GridAlign::end)
          .grid_breaks({.before=GridBreak::column})).build();
  auto f = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, GridFragmentainer::column});
  if (!f) throw std::runtime_error(f.error().message);
  if (f->page_count != 2 || f->content_extent != 200 || f->overflow_extent != 200 ||
      !f->continuous.item_breaks.empty() || f->slices.size() != 2 || f->slices[0].offset != 50 ||
      f->slices[0].clip.size.height != 50 || f->slices[1].page_index != 1 ||
      f->slices[1].clip.origin.y != 100 || f->slices[1].clip.size.height != 100)
    throw std::runtime_error("an abspos item changed the flow or broke at an empty Grid line");
}

void external() {
  auto p = parse_grid_placement("align-self:center").value();
  p.external_containing_block = Rect{{}, {100,100}};
  auto root = grid().size(25,400).child(div().absolute().size(25,100).grid_placement(p))
      .child(div().h(400)).build();
  for (bool single : {false,true}) {
    GridFragmentContext ctx{100, {}, GridFragmentainer::column};
    ctx.external_unfragmented = single;
    const auto f = layout_grid_fragment_flow(grid_test::grid_node(root), {}, ctx).value();
    const auto& s = f.slices;
    if (f.content_extent != 400 || f.overflow_extent != 400 || s.size() != (single ? 5 : 6) ||
        s[0].child_index != 1 || s[4].child_index || s[4].page_index != 1 ||
        s[4].offset != 50 || s[4].clip.size.height != (single ? 100 : 50) ||
        (!single && (s.back().page_index != 2 || s.back().clip.origin.y != 200)))
      throw std::runtime_error("an absolute box must follow its own containing block's fragmentation");
  }
}

void reposition() {
  auto root = grid().w(20).grid_template(parse_grid_template("grid:25px [m] 40px / 20px").value())
      .child(div().absolute().size(20,10).grid_placement(
          parse_grid_placement("grid-row:m / -1;align-self:center").value()))
      .child(div().row_start(2).grid_breaks({.before=GridBreak::column}))
      .child(div().absolute().size(20,80).bottom(-80)).build();
  const auto& node = grid_test::grid_node(root);
  for (auto host : {GridFragmentainer::page, GridFragmentainer::column}) {
    const auto f = layout_grid_fragment_flow(node, {}, {100, {}, host}).value();
    const auto& s = f.slices;
    const bool cut = host == GridFragmentainer::column;
    if (s[0].child_index != 1 || s[1].child_index || s[1].clip.origin.y != 40 ||
        s[1].page_index != cut || s[1].offset != (cut ? 15 : 40) ||
        s[2].clip.origin.y != 65 || s[2].page_index != cut || s[2].offset != (cut ? 40 : 65) ||
        f.content_extent != (cut ? 140 : 65) || f.overflow_extent != (cut ? 220 : 145))
      throw std::runtime_error("positioned named line, end inset or continuous source moved incorrectly");
  }
}

void rtl() {
  auto root = grid().size(120,20).grid_template(parse_grid_template("grid:20px / 120px;direction:rtl").value())
      .child(div().absolute().size(90,20).justify_self(GridAlign::end)).build();
  const auto f = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {60, {}, GridFragmentainer::page, true}).value();
  const auto& s = f.slices;
  if (s.size() != 2 || s[0].offset != 30 || s[0].clip.origin.x != 60 || s[0].clip.size.width != 30 ||
      s[1].clip.origin.x || s[1].clip.size.width != 60 || s[1].page_index != 1)
    throw std::runtime_error("reversed positioned clips were not taken from the right edge");
}
} // namespace

int main() {
  try { split(); external(); reposition(); rtl(); }
  catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}

#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// §§9, 11, 11.6. Both participants are inside a subgrid. The outer
// Grid must export their shared baseline, not the first empty box.
bool check(bool last, bool nested, bool rotate, bool rtl) {
  const auto parent = parse_grid_template(
      "grid:80px / 10px 60px 10px;align-items:start").value();
  const std::string rows = rotate ? "grid:30px 30px / subgrid;writing-mode:vertical-lr;"
                                  : "grid:subgrid / 30px 30px;";
  const auto axis = rotate ? "justify-items:" : "align-items:";
  const auto align = last ? "last baseline" : "baseline";
  const auto sub = parse_grid_template(rows + (rtl ? "direction:rtl;" : "") + axis + align).value();
  const auto p = parse_grid_placement("writing-mode:horizontal-tb").value();
  auto mid = grid().grid_template(sub).pt(3).pb(4)
      .child(div().h(10).grid_placement(p)).child(div().h(28).grid_placement(p));
  if (rotate) mid = std::move(mid).grid_placement(parse_grid_placement("writing-mode:vertical-lr").value());
  auto inner = nested ? grid().grid_template(parse_grid_template("grid:subgrid / 60px").value())
      .child(std::move(mid)).build() : std::move(mid).build();
  auto root = grid().grid_template(parent)
      .child(div().h(5)).child(std::move(inner)).child(div().h(6)).build();
  const auto& node = grid_test::grid_node(root);
  for (int i = 0; i < 2; ++i) {
    (void)node.layout_grid({});
    const auto& first = grid_test::grid_node(node.children()[1]);
    const auto& subject = nested ? grid_test::grid_node(first.children()[0]) : first;
    const float target = last ? 76 : 31;
    for (const auto& child : subject.children()) {
      const auto rect = child->layout_bounds().value();
      if (rect.origin.y + rect.size.height != target) {
        std::cerr << "participant " << rect.origin.y + rect.size.height << " vs " << target << '\n';
        return false;
      }
    }
    if (node.block_baseline(last) != target || node.block_baseline(!last) != target) {
      std::cerr << "export " << node.block_baseline(last).value_or(-1) << " vs " << target << '\n';
      return false;
    }
    root->offset_layout({7, 80});
  }
  return true;
}

bool edges(bool group) {
  // A subgrid's first occupied row can be in the middle of the parent.
  // Relative shifts on both the subgrid and its items must not leak out.
  const auto parent = parse_grid_template(
      "grid:40px 40px 40px / 10px 60px 10px;align-items:start").value();
  const auto sub = parse_grid_template(group ? "grid:subgrid / 30px 30px;align-items:baseline"
                                             : "grid:subgrid / 30px 30px;align-items:start").value();
  for (int row : {1, 2, 3}) {
    const auto pos = parse_grid_placement("grid-row:" + std::to_string(row) + ";top:5px").value();
    auto mid = grid().grid_template(sub).relative().grid_placement(
        parse_grid_placement("grid-row:1/-1;grid-column:2;top:17px").value())
        .child(div().relative().grid_placement(pos).h(10))
        .child(div().relative().grid_placement(pos).h(28));
    auto root = grid().grid_template(parent).child(div().h(5).row_start(1).col_start(1))
        .child(std::move(mid)).child(div().h(6).row_start(3).col_start(3)).build();
    const auto& node = grid_test::grid_node(root);
    (void)node.layout_grid({});
    const auto& inner = grid_test::grid_node(node.children()[1]);
    if (inner.children()[1]->layout_bounds()->origin.y != 17 + (row - 1) * 40 + 5 ||
        node.block_baseline() != (group && row == 1 ? 28 : 5) ||
        node.block_baseline(true) != (group && row == 3 ? 108 : 86)) {
      std::cerr << "edge group/row: " << group << '/' << row << '\n';
      return false;
    }
  }
  return true;
}
} // namespace

int main() {
  int failures = 0;
  for (bool last : {false, true})
    for (bool nested : {false, true})
      for (bool rotate : {false, true})
        for (bool rtl : {false, true})
          if (!check(last, nested, rotate, rtl)) {
            std::cerr << "last/nested/rotate/rtl: " << last << nested << rotate << rtl << '\n';
            ++failures;
          }
  return failures != 0 || !edges(false) || !edges(true);
}

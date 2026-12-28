#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// CSSWG #6057 diagnostic: record the current grouping interpretation,
// not an independent reason to waive a reftest. No fonts or text needed.
void check(bool rtl, bool first_peer, bool last_peer) {
  const auto spec = parse_grid_template("grid:100px / repeat(3,20px);"
      "writing-mode:vertical-lr;text-orientation:sideways").value();
  const auto peer = parse_grid_placement(first_peer ? "margin-left:20px;align-self:baseline"
                                                    : "margin-left:20px;align-self:self-start");
  auto root = grid().grid_template(spec).size(100, 60)
      .child(div().size(40, 20).grid_placement(peer.value()))
      .child(div().size(40, 20).align_self(last_peer ? GridAlign::last_baseline : GridAlign::self_end))
      .child(div().size(10, 20)).build();
  const auto& grid = grid_test::grid_node(root);
  auto subject = parse_grid_placement("writing-mode:horizontal-tb").value();
  subject.rtl = rtl;
  const auto probe = [&](GridAlign align, float expected) {
    subject.align_self = align;
    grid.children()[2]->set_grid_placement(subject);
    (void)root->layout({});
    // First peer's margin box starts at zero, its left border at 20.
    grid_test::expect(root, 0, {{0, 0}, {60, 20}});
    grid_test::expect(root, 1, {{60, 20}, {40, 20}});
    grid_test::expect(root, 2, {{expected, 40}, {10, 20}});
  };
  const auto start = rtl ? 90.F : 0.F;
  const auto end = rtl ? 0.F : 90.F;
  probe(GridAlign::self_end, end);
  probe(GridAlign::last_baseline, last_peer ? 60.F : end);
  probe(GridAlign::baseline, first_peer ? 20.F : start);
  probe(GridAlign::self_start, start);
  probe(GridAlign::last_baseline, last_peer ? 60.F : end);
}
} // namespace

int main() {
  try {
    for (bool rtl : {false, true})
      for (bool first : {false, true})
        for (bool last : {false, true}) check(rtl, first, last);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

struct Lines final : StyledElement, GridIntrinsicMeasurement {
  Lines() : StyledElement(Style{.preferred_size={10, 20}}) {}
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_baseline(Size, DpiScale, bool last, bool width) const override {
    if (width) return {};
    return last ? 13 : 4;
  }
};

void check(std::string_view label, std::optional<float> got, float expected) {
  if (got != expected)
    throw std::runtime_error(std::string(label) + ": got " + std::to_string(got.value_or(-1)) +
                             ", expected " + std::to_string(expected));
}

// CSS Align §9.1 looks THROUGH an ordinary block for the first/last
// contributing in-flow child. Empty siblings have height but no baseline.
void aligned(bool last) {
  auto tracks = parse_grid_template("grid:100px / 50px 10px").value();
  tracks.align_items = last ? GridAlign::last_baseline : GridAlign::baseline;
  auto block = div().m(2).p(3).child(div().absolute().child(std::make_unique<Lines>()))
      .child(div().h(7)).child(div().p(2).child(std::make_unique<Lines>())).child(div().h(11))
      .child(div().absolute().child(std::make_unique<Lines>()));
  auto root = grid().grid_template(tracks).child(std::move(block)).child(div().h(10)).build();
  const auto& node = grid_test::grid_node(root);
  for (int i = 0; i < 2; ++i) {
    (void)node.layout_grid({});
    // 52px outer block. Lines at 2 + 3 + 7 + 2 + (4 or 13).
    const float y = last ? 48 : 0;
    const auto& stack = dynamic_cast<const StyledElement&>(*node.children()[0]);
    check("first sibling", stack.children()[1]->layout_bounds()->size.height, 7);
    check("line origin", stack.children()[2]->layout_bounds()->origin.y, y + 12);
    check("block", node.children()[0]->layout_bounds()->origin.y, y);
    check("export", node.block_baseline(last), y + (last ? 27 : 18));
    check("peer", node.children()[1]->layout_bounds()->origin.y, y + (last ? 17 : 8));
    root->offset_layout({31, 72});
  }
}

void scroll() {
  auto root = grid().grid_template(parse_grid_template("grid:60px / 50px;align-items:start").value())
      .child(div().m(2).h(30).overflow_hidden().child(std::make_unique<Lines>())).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  check("first scroll line", node.block_baseline(), 6);
  check("legacy last scroll edge", node.block_baseline(true), 32);
}

void minimum() {
  auto root = grid().grid_template(parse_grid_template("grid:100px / 50px;align-items:start").value())
      .child(div().grid_placement(parse_grid_placement("min-height:60px").value())
          .child(div().h(7)).child(div().h(9))).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  const auto& block = dynamic_cast<const StyledElement&>(*node.children()[0]);
  check("small child", block.children()[0]->layout_bounds()->size.height, 7);
  check("minimum stays on block", block.layout_bounds()->size.height, 60);
}

void flex() {
  auto child = std::make_unique<FlexElement>(FlexStyle{.align_items=FlexAlign::start});
  child->set_box_style(Style{.preferred_size={50, 45}});
  child->append_child(std::make_unique<Lines>());
  auto* box = child.get();
  auto root = grid().grid_template(parse_grid_template("grid:100px / 50px;align-items:center").value())
      .child(std::move(child)).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  for (bool last : {false, true}) {
    const float line = last ? 13 : 4;
    check("native flex", box->block_baseline(last), line);
    check("flex export", node.block_baseline(last), 27.5F + line);
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto run : {+[]{ aligned(false); }, +[]{ aligned(true); }, minimum, scroll, flex}) {
    try { run(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; ++failures; }
  }
  return failures != 0;
}

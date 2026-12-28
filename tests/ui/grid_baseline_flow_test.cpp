#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// The shifted border participates in painting, not in the Grid's
// exported baseline. A second layout must not accumulate translations.
void movement(bool vertical, bool sticky) {
  auto p = parse_grid_placement("left:20%;top:15%").value();
  if (sticky) p.sticky = GridStickyPosition{{{}, {100, 100}}};
  auto tracks = parse_grid_template("grid:100px/100px;place-items:start;text-orientation:sideways").value();
  if (vertical) tracks.writing_mode = GridWritingMode::vertical_lr;
  auto root = grid().grid_template(tracks).child(div().size(30, 40).relative().grid_placement(p)).build();
  const auto& box = grid_test::grid_node(root);
  for (int i = 0; i < 2; ++i) {
    (void)box.layout_grid({});
    grid_test::expect(root, 0, {{20, 15}, {30, 40}});
    for (bool last : {false, true})
      if (box.block_baseline(last) != (vertical ? 0 : 40))
        throw std::runtime_error("exported a positioned baseline");
    root->offset_layout({17, 23});
  }
}

void nested(bool last, bool scroll) {
  auto inner = grid().grid_template(parse_grid_template("grid:100px/80px;align-items:start").value())
      .m(3).h(40).overflow_hidden().grid_placement({.scrollable_y=scroll})
      .child(div().size(10, 61).relative().top(20));
  auto tracks = parse_grid_template("grid:120px/80px 80px").value();
  tracks.align_items = last ? GridAlign::last_baseline : GridAlign::baseline;
  auto root = grid().grid_template(tracks).child(std::move(inner)).child(div().h(10)).build();
  const auto& box = grid_test::grid_node(root);
  (void)box.layout_grid({});
  const auto& row = box.children()[0];
  const float line = scroll ? 43 : 64; // margin + (border edge or content baseline)
  if (grid_test::grid_node(row).block_baseline(last) != line)
    throw std::runtime_error("wrong block scroll extent");
  const float start = row->layout_bounds()->origin.y;
  if (box.children()[1]->layout_bounds()->origin.y != start + line - 10 ||
      box.block_baseline(last) != start + line)
    throw std::runtime_error("baseline of nested Grid disagrees with peer");
}

class Lines final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Lines(bool vertical) : StyledElement(Style{}) {
    set_grid_placement({.scrollable_x=vertical, .scrollable_y=!vertical});
  }
  float grid_min_content_width(DpiScale) const override { return 20; }
  std::optional<float> grid_baseline(Size, DpiScale, bool last, bool) const override {
    return last ? 70 : -5;
  }
};

void outside(bool vertical) {
  auto tracks = parse_grid_template("grid:40px / 20px").value();
  if (vertical) tracks.writing_mode = GridWritingMode::vertical_rl;
  auto root = grid().grid_template(tracks).child(std::make_unique<Lines>(vertical)).build();
  const auto& box = grid_test::grid_node(root);
  (void)box.layout_grid({});
  if (box.block_baseline() != 0 || box.block_baseline(true) != 40)
    throw std::runtime_error("scrolling widget exported a baseline outside its border");
}
} // namespace

int main() {
  try {
    for (bool vertical : {false, true}) {
      outside(vertical);
      for (bool sticky : {false, true}) movement(vertical, sticky);
    }
    for (bool last : {false, true})
      for (bool scroll : {false, true}) nested(last, scroll);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

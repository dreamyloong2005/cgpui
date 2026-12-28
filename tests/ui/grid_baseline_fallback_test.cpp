#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void singleton(std::string_view mode, std::string_view child, std::string_view baseline,
               Point expected) {
  auto g = grid().grid_template(parse_grid_template(
      std::string("display:grid;grid:100px / 100px;writing-mode:") + std::string(mode)).value())
      .child(div().size(20, 30).grid_placement(parse_grid_placement(
          std::string(child) + ";place-self:" + std::string(baseline)).value())).build();
  (void)g->layout({});
  grid_test::expect(g, 0, {expected, {20, 30}});
}

void fallback() {
  // Box Alignment §4.2 / CSSWG #13539: first and last fall back to
  // safe self-start and self-end, not the Grid's start and end.
  singleton("horizontal-tb", "direction:rtl", "first baseline", {80, 0});
  singleton("horizontal-tb", "direction:rtl", "last baseline", {0, 70});
  singleton("vertical-rl", "writing-mode:horizontal-tb", "baseline", {0, 0});
  singleton("vertical-lr", "writing-mode:horizontal-tb;direction:rtl", "last baseline", {0, 70});
  singleton("horizontal-tb", "writing-mode:vertical-rl;direction:rtl", "baseline", {80, 70});
  singleton("vertical-rl", "writing-mode:vertical-lr;direction:rtl", "last baseline", {80, 0});
}

void opposing_sets() {
  // The two last-baseline items share a baseline. A third, orthogonal
  // item requests first baseline and must use its own left fallback.
  auto g = grid().grid_template(parse_grid_template(
      "grid:100px / repeat(3,10px);writing-mode:vertical-rl;text-orientation:sideways;"
      "align-items:last baseline").value())
      .child(div().size(30, 10))
      .child(div().size(20, 10))
      .child(div().size(10, 10).grid_placement(parse_grid_placement(
          "writing-mode:horizontal-tb;align-self:baseline").value())).build();
  (void)g->layout({});
  grid_test::expect(g, 0, {{0, 0}, {30, 10}});
  grid_test::expect(g, 1, {{0, 10}, {20, 10}});
  grid_test::expect(g, 2, {{0, 20}, {10, 10}});
}

class HorizontalLines final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  HorizontalLines() : StyledElement(Style{.preferred_size = {20, 30}}) {
    set_grid_placement(parse_grid_placement("writing-mode:horizontal-tb").value());
  }
  float grid_min_content_width(DpiScale) const override { return 20; }
  std::optional<float> grid_baseline(Size, DpiScale, bool last, bool width) const override {
    if (width) return {};
    return last ? 24 : 14;
  }
};

void vertical_column(GridWritingMode mode, bool rtl, bool last) {
  auto t = parse_grid_template("grid:20px 20px / 100px;text-orientation:sideways").value();
  t.writing_mode = mode;
  t.rtl = rtl;
  t.justify_items = last ? GridAlign::last_baseline : GridAlign::baseline;
  auto g = grid().grid_template(t)
      .child(div().size(20, 10))
      .child(std::make_unique<HorizontalLines>()).build();
  (void)g->layout({});
  // Align §9.1: the column runs across the page. The vertical item's
  // synthesized baseline assumes horizontal-tb, sharing the horizontal
  // item's downward block flow even if the Grid's inline axis runs up.
  // Both baselines must meet at y=14 (first) or y=100-30+24 (last).
  const bool rl = mode == GridWritingMode::vertical_rl || mode == GridWritingMode::sideways_rl;
  grid_test::expect(g, 0, {{rl ? 20.F : 0.F, last ? 84.F : 4.F}, {20, 10}});
  grid_test::expect(g, 1, {{rl ? 0.F : 20.F, last ? 70.F : 0.F}, {20, 30}});
}

} // namespace

int main() {
  try {
    fallback();
    opposing_sets();
    for (auto mode : {GridWritingMode::vertical_lr, GridWritingMode::vertical_rl,
                      GridWritingMode::sideways_lr, GridWritingMode::sideways_rl})
      for (bool rtl : {false, true})
        for (bool last : {false, true}) vertical_column(mode, rtl, last);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

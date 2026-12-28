#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// One Ahem-like line. The same horizontal subject can supply either
// baseline; the shared physical axis determines which one is requested.
class Line final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Line(float em, GridPlacement placement)
      : StyledElement(Style{.preferred_size={em, em}}), em_(em) {
    set_grid_placement(placement);
  }
  float grid_min_content_width(DpiScale) const override { return em_; }
  std::optional<float> grid_alignment_baseline(
      Size, DpiScale, bool, bool width, GridBaselineKind kind) const override {
    if (width) return {};
    return em_ * (kind == GridBaselineKind::central ? .5F : .8F);
  }

 private:
  float em_;
};

void shared_vertical_axis(bool vertical_parent, bool synthesize) {
  // WPT subgrid-baseline-004, and the inverse writing-mode pair.
  // In both cases the subgrid shares physical Y but has its own X.
  const auto parent = parse_grid_template(vertical_parent
      ? "grid:50px 50px / auto auto;writing-mode:vertical-lr;place-items:start baseline"
      : "grid:auto auto / 50px 50px;place-items:baseline start").value();
  const auto child = parse_grid_template(vertical_parent
      ? "grid-template-rows:subgrid;place-items:baseline start"
      : "grid-template-columns:subgrid;writing-mode:vertical-lr;place-items:start baseline").value();
  const auto span = parse_grid_placement(vertical_parent
      ? "grid-column:1/3;grid-row:2;writing-mode:horizontal-tb"
      : "grid-row:1/3;grid-column:2;writing-mode:vertical-lr").value();
  const auto row = parse_grid_placement("grid-row:2;writing-mode:horizontal-tb").value();
  const auto col = parse_grid_placement("grid-column:2;writing-mode:horizontal-tb").value();
  const auto nested = vertical_parent ? row : col;
  AnyElement subject = synthesize ? div().size(32, 32).grid_placement(nested).build()
                                  : std::make_unique<Line>(32, nested);
  auto root = grid().grid_template(parent).w(100)
      .child(std::make_unique<Line>(48, vertical_parent ? col : row))
      .child(grid().grid_template(child).grid_placement(span).pb(20).child(std::move(subject))).build();
  (void)root->layout({});
  // Central: 24 - 16. Alphabetic: 38.4 - 25.6 (or bottom edge 32).
  const float shift = vertical_parent ? 8 : (synthesize ? 6.4F : 12.8F);
  grid_test::expect(root, 0, {{0, 0}, {48, 48}});
  grid_test::expect(grid_test::grid_node(root).children()[1], 0, {{50, shift}, {32, 32}});
}

void standalone_horizontal_axis() {
  const auto sub = parse_grid_template(
      "grid-template-columns:subgrid;writing-mode:vertical-lr;place-items:baseline start").value();
  auto root = grid().grid_template(parse_grid_template("grid:40px 40px / 80px").value())
      .child(grid().grid_template(sub).row_span_full()
          .child(div().size(20, 20)).child(div().size(40, 20))).build();
  (void)root->layout({});
  // The unshared X axis retains the vertical subgrid's central baseline.
  const auto& child = grid_test::grid_node(root).children()[0];
  grid_test::expect(child, 0, {{10, 0}, {20, 20}});
  grid_test::expect(child, 1, {{0, 40}, {40, 20}});
}
} // namespace

int main() {
  try {
    for (bool vertical : {false, true})
      for (bool synthesize : {false, true}) shared_vertical_axis(vertical, synthesize);
    standalone_horizontal_axis();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

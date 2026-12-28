#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §12.1: only the outer Grid controls the order of the passes.
// A and B overlap. B seeds the shared column at 20, A produces 40,
// then B produces 40 and A produces 80. No further iteration.
void cycle(std::string mode, std::string shared, bool stretch = true) {
  const bool horizontal = mode == "horizontal-tb";
  const auto writing = "writing-mode:" + mode + ";";
  const auto pos = writing + "grid-area:1/1;";
  auto a = parse_grid_placement(pos + "inline-size:100%;align-self:start;aspect-ratio:" +
                               (horizontal ? "1/2" : "2/1")).value();
  auto b = parse_grid_placement(pos +
      "block-size:100%;justify-self:start;min-inline-size:20px;aspect-ratio:1").value();
  auto sub = grid().grid_template(parse_grid_template(writing + "grid:" + shared).value())
      .grid_placement(parse_grid_placement(writing + (stretch ? "" : "align-self:start")).value())
      .child(div().grid_placement(a)).child(div().grid_placement(b));
  auto root = grid().grid_template(parse_grid_template(writing + "display:inline-grid;grid:auto/auto").value())
      .child(std::move(sub)).build();
  for (int i = 0; i < 2; ++i) {
    const auto& box = grid_test::grid_node(root);
    const auto result = box.layout_grid({});
    if (result.columns.sizes.at(0) != 40 || result.rows.sizes.at(0) != 80)
      throw std::runtime_error(mode + " " + shared + " " + result.columns.resolved_css() + "/" + result.rows.resolved_css());
    grid_test::expect(box.children()[0], 0, {{}, horizontal ? Size{40,80} : Size{80,40}});
  }
}

// Cyclic gap percentages contribute zero even if a feedback pass
// reconstructs the standalone rows from previously fitted columns.
void gap(std::string css, float width, float expected_gap) {
  auto sub = grid().grid_template(parse_grid_template("grid:auto / subgrid;column-gap:" + css).value())
      .col_span_full().child(div().w(20)).child(div().w(20));
  auto g = grid().grid_template(parse_grid_template("display:inline-grid;grid:auto / auto auto").value())
      .child(std::move(sub)).build();
  const auto layout = grid_test::grid_node(g).layout_grid({});
  if (layout.box.size.width != width)
    throw std::runtime_error("gap " + css + " produced " + layout.columns.resolved_css());
  const auto actual = layout.subgrids.at(0).columns.offsets.at(1) - layout.subgrids.at(0).columns.sizes.at(0);
  if (actual != expected_gap)
    throw std::runtime_error("lost final percentage gap");
}

struct Probe final : StyledElement, GridIntrinsicMeasurement {
  Probe() : StyledElement(Style{}) {}
  mutable std::optional<Size> first;
  float grid_min_content_width(DpiScale) const override { return 15; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 15; }
  LayoutOutput layout(LayoutInput in) const override {
    if (!first) first = in.constraints.max_size;
    const auto size = constrain_size({15, 15}, in.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void estimate(std::string mode, bool rotated) {
  const bool horizontal = mode == "horizontal-tb";
  const auto outer = "writing-mode:" + mode + ";";
  const auto inner = !rotated ? outer : horizontal ? "writing-mode:vertical-lr;" : "writing-mode:horizontal-tb;";
  const auto tracks = rotated ? "grid:subgrid / minmax(0,40px) auto" : "grid:minmax(0,40px) auto / subgrid";
  auto known = std::make_unique<Probe>(), unknown = std::make_unique<Probe>();
  unknown->set_grid_placement(parse_grid_placement(rotated ? "grid-column:2" : "grid-row:2").value());
  const auto *a = known.get(), *b = unknown.get();
  auto sub = grid().grid_template(parse_grid_template(inner + tracks).value())
      .grid_placement(parse_grid_placement(inner).value()).child(std::move(known)).child(std::move(unknown));
  auto root = grid().grid_template(parse_grid_template(outer + "grid:30px / auto").value())
      .child(std::move(sub)).build();
  (void)root->layout({});
  auto first = [&](const Probe* p) { return horizontal ? p->first->height : p->first->width; };
  if (first(a) != 40 || !std::isinf(first(b)))
    throw std::runtime_error(mode + " " + tracks + " first " + std::to_string(first(a)) + "/" + std::to_string(first(b)));
}
} // namespace

int main() {
  int failures = 0;
  try {
    gap("25%", 40, 10);
    gap("calc(25% + 4px)", 44, 15);
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  for (auto mode : {"horizontal-tb", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl"}) {
    for (bool rotated : {false, true}) {
      try { estimate(mode, rotated); }
      catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
    }
    try { cycle(mode, "auto / subgrid", false); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
    for (auto tracks : {"auto / subgrid", "subgrid / auto", "subgrid / subgrid"}) {
      try { cycle(mode, tracks); }
      catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
    }
  }
  return failures != 0;
}

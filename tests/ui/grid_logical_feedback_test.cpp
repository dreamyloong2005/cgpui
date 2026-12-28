#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// §12.1 steps 1–4: B seeds a 20px column. A makes the row 40px.
// B now contributes 40px, then A contributes 80px. No fifth step.
void feedback(std::string mode, bool nested) {
  const bool horizontal = mode == "horizontal-tb";
  const auto writing = "writing-mode:" + mode + ";";
  const auto common = writing + "grid-area:1/1;";
  const auto a = parse_grid_placement(common + "inline-size:100%;align-self:start;aspect-ratio:" +
                                      (horizontal ? "1/2" : "2/1")).value();
  const auto b = parse_grid_placement(common +
      "block-size:100%;justify-self:start;min-inline-size:20px;aspect-ratio:1").value();
  auto box = grid().grid_template(parse_grid_template(writing + "display:inline-grid;grid:auto / auto").value())
      .grid_placement(parse_grid_placement(writing + "place-self:start").value())
      .child(div().grid_placement(a)).child(div().grid_placement(b)).build();
  const auto expected = horizontal ? Size{40, 80} : Size{80, 40};
  auto host = nested ? grid().css_grid().grid_cols({GridTrack::max_content()}).child(std::move(box)).build()
                     : std::move(box);
  for (int pass = 0; pass < 2; ++pass) {
    const auto result = grid_test::grid_node(host).layout_grid({});
    if (result.box.size.width != expected.width || result.box.size.height != expected.height)
      throw std::runtime_error(mode + (nested ? " nested: " : ": ") + result.columns.resolved_css() +
                               " columns, " + result.rows.resolved_css() + " rows");
    const auto& root = nested ? grid_test::grid_node(host).children()[0] : host;
    grid_test::expect(root, 0, {{0, 0}, expected});
    grid_test::expect(root, 1, {{0, mode == "sideways-lr" ? -40.F : 0.F}, {80, 80}});
  }
}

// A definite block maximum supplies the initial area, not the final
// fitted row size. Its neighbor's indefinite maximum must stay infinite.
struct Probe final : StyledElement {
  Probe() : StyledElement(Style{}) {}
  mutable int count = 0;
  mutable float first_width = -1;
  LayoutOutput layout(LayoutInput in) const override {
    if (++count > 256) throw std::runtime_error("repeated nested vertical probes");
    if (count == 1) first_width = in.constraints.max_size.width;
    auto size = constrain_size({15, 20}, in.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void estimates() {
  auto known = std::make_unique<Probe>(), unknown = std::make_unique<Probe>();
  unknown->set_grid_placement(parse_grid_placement("grid-row:2").value());
  auto *a = known.get(), *b = unknown.get();
  auto root = grid().grid_template(parse_grid_template(
      "writing-mode:vertical-rl;grid:minmax(0,40px) auto / auto").value())
      .w(30).child(std::move(known)).child(std::move(unknown)).build();
  (void)root->layout({});
  if (a->first_width != 40 || !std::isinf(b->first_width))
    throw std::runtime_error("initial block-axis estimates");
}

// When width is fixed, there is no later width probe to invalidate
// the height probe's zero percentage basis.
void reflow() {
  const std::string mode = "writing-mode:vertical-lr;";
  auto inner = grid().grid_template(parse_grid_template(mode + "grid:10px / 10px").value())
      .grid_placement(parse_grid_placement(mode + "min-inline-size:100px;padding-block-start:10%").value())
      .child(div());
  auto outer = grid().grid_template(parse_grid_template(mode + "display:inline-grid;grid:100px / auto").value())
      .child(std::move(inner)).build();
  (void)outer->layout({});
  grid_test::expect(grid_test::grid_node(outer).children().front(), 0, {{10, 0}, {10, 10}});
}

void depth() {
  const std::string mode = "writing-mode:vertical-lr";
  auto inner = std::make_unique<Probe>();
  auto* leaf = inner.get();
  AnyElement root = std::move(inner);
  for (int i = 0; i < 8; ++i)
    root = grid().grid_template(parse_grid_template(mode).value())
        .grid_placement(parse_grid_placement(mode).value()).child(std::move(root)).build();
  const auto snapshot = grid_test::grid_node(root).layout_grid({});
  if (snapshot.box.size.width != 15 || snapshot.box.size.height != 20 ||
      !leaf->layout_bounds() || leaf->layout_bounds()->size.height != 20)
    throw std::runtime_error("stale geometry from an intrinsic probe");
}

void ratio_floor(std::string mode, std::string track, float row, std::string extra = {}) {
  const auto common = "writing-mode:" + mode + ";";
  auto item = parse_grid_placement(common + "aspect-ratio:1;place-self:start;min-inline-size:20px;" + extra).value();
  auto root = grid().grid_template(parse_grid_template(
      common + "display:inline-grid;grid:auto / " + track).value()).child(div().grid_placement(item)).build();
  const auto result = grid_test::grid_node(root).layout_grid({});
  if (result.rows.sizes[0] != row)
    throw std::runtime_error(mode + " ratio: " + track + " " + extra + " got " + result.rows.resolved_css());
  const auto size = mode == "horizontal-tb" ? Size{20, row} : Size{row, 20};
  grid_test::expect(root, 0, {{0, 0}, size});
}
} // namespace

int main() {
  try {
    for (bool nested : {false, true})
      for (auto mode : {"horizontal-tb", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl"})
        feedback(mode, nested);
    estimates();
    depth();
    reflow();
    for (auto mode : {"horizontal-tb", "vertical-lr", "vertical-rl"}) {
      ratio_floor(mode, "auto", 20);
      ratio_floor(mode, "10px", 20);
      ratio_floor(mode, "100px", 20);
      ratio_floor(mode, "auto", 30, "padding-block-start:50%");
      ratio_floor(mode, "100px", 70, "padding-block-start:50%");
      ratio_floor(mode, "100px", 10, "max-block-size:10px");
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

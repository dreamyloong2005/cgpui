#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

void nested(bool vertical, std::string rows, float height, float expected, bool span = false) {
  const auto tracks = parse_grid_template(vertical
      ? "display:inline-grid;writing-mode:vertical-rl;grid:max-content / " + rows + ";justify-content:space-between"
      : "display:inline-grid;grid:" + rows + " / max-content;align-content:space-between").value();
  std::string child = vertical ? "align-self:start;writing-mode:vertical-rl" : "justify-self:start";
  if (span) child += vertical ? ";grid-column:1/3" : ";grid-row:1/3";
  const auto placement = parse_grid_placement(child + ";aspect-ratio:2;height:100%").value();
  const auto mode = parse_grid_placement(vertical ? "writing-mode:vertical-rl" : "").value();
  auto inner = grid().grid_template(tracks).grid_placement(mode).h(height).child(div().grid_placement(placement));
  auto root = div().css_grid().grid_cols({GridTrack::max_content()}).child(std::move(inner)).build();
  for (int pass = 0; pass < 2; ++pass) {
    const auto result = grid_node(root).layout_grid({});
    if (result.columns.sizes.at(0) != expected)
      throw std::runtime_error(rows + " expected " + std::to_string(expected) + " got " + result.columns.resolved_css());
    const auto& box = grid_node(root).children().at(0);
    grid_test::expect(box, 0, {{0, 0}, {expected, expected / 2}});
  }
}

// A vertical run has a width that depends on how many lines fit in
// the assigned height. Observe the initial estimate, not just placement.
struct Run final : StyledElement, GridIntrinsicMeasurement {
  Run() : StyledElement(Style{}) {
    set_grid_placement(parse_grid_placement("writing-mode:vertical-lr;align-self:start").value());
  }
  mutable std::vector<float> heights;
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 20; }
  LayoutOutput layout(LayoutInput in) const override {
    const auto height = in.constraints.max_size.height;
    heights.push_back(height);
    const auto size = constrain_size({height < 40 ? 40.F : height < 80 ? 20.F : 10.F, 80}, in.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

// The parent area is the percentage or stretch basis of the middle
// Grid, not of its ratio descendant. Both levels can be indefinite.
void through_grid(std::string outer, std::string placement, float expected) {
  auto middle = grid().grid_template(parse_grid_template("grid:50% / max-content").value())
      .grid_placement(parse_grid_placement(placement).value())
      .child(div().grid_placement(parse_grid_placement("height:100%;aspect-ratio:2;justify-self:start").value()));
  auto root = div().grid_template(parse_grid_template("grid:" + outer + " / max-content").value())
      .h(120).child(std::move(middle)).build();
  const auto layout = grid_node(root).layout_grid({});
  if (layout.columns.sizes.at(0) != expected)
    throw std::runtime_error(outer + " " + placement + " expected " + std::to_string(expected) +
                             " got " + layout.columns.resolved_css());
  const auto& box = grid_node(root).children().at(0);
  grid_test::expect(box, 0, {{0, 0}, {expected, expected / 2}});
}

void pending_distribution() {
  auto run = std::make_unique<Run>();
  run->set_grid_placement(parse_grid_placement("writing-mode:vertical-lr;grid-row:1/3;align-self:start").value());
  const auto* leaf = run.get();
  auto root = div().grid_template(parse_grid_template(
      "grid:20px 20px minmax(50px,auto) / max-content;align-content:space-between").value())
      .h(120).child(std::move(run)).build();
  const auto layout = grid_node(root).layout_grid({});
  if (leaf->heights.empty() || leaf->heights.front() != 40 ||
      layout.rows.offsets.at(1) != 35 || layout.rows.offsets.at(2) != 70)
    throw std::runtime_error("indefinite row inflated initial gaps: " +
                             std::to_string(leaf->heights.at(0)));
}

void nested_cost(bool wrapped) {
  auto run = std::make_unique<Run>();
  const auto* leaf = run.get();
  AnyElement box = std::move(run);
  for (int i = 0; i < 8; ++i) {
    auto item = div().css_grid().grid_cols({GridTrack::max_content()}).child(std::move(box));
    box = wrapped ? std::move(item).focusable().build() : std::move(item).build();
  }
  (void)box->layout({});
  if (leaf->heights.size() > 128)
    throw std::runtime_error("repeated feedback probes: " + std::to_string(leaf->heights.size()));
}

void estimate() {
  auto run = std::make_unique<Run>();
  const auto* leaf = run.get();
  auto root = div().css_grid().grid_cols({GridTrack::max_content()})
      .child(div().grid_template(parse_grid_template(
          "grid:minmax(10px,40px) auto / max-content").value()).h(25).child(std::move(run))).build();
  const auto layout = grid_node(root).layout_grid({});
  // The second, unrelated auto row must not erase the first row's definite maximum.
  if (leaf->heights.empty() || leaf->heights.front() != 40 || layout.columns.sizes.at(0) != 40)
    throw std::runtime_error("initial estimate and fitted height were not distinguished");
}

} // namespace

int main() {
  try {
    for (bool vertical : {false, true}) {
      nested(vertical, "40px", 120, 80);
      nested(vertical, "50%", 120, 120);
      nested(vertical, "1fr", 120, 240);
      nested(vertical, "minmax(10px,40px)", 15, 30);
      nested(vertical, "minmax(auto,40px)", 70, 80);
      nested(vertical, "20px 20px", 120, 240, true);
      nested(vertical, "20px 20px", 0, 80, true);
    }
    estimate();
    pending_distribution();
    for (const auto& row : {"120px", "1fr", "auto", "minmax(30px,90px)"}) {
      const float h = row[0] == 'm' ? 90 : 120;
      through_grid(row, "", h);
      through_grid(row, "height:100%", h);
      through_grid(row, "height:50%", h / 2);
      through_grid(row, "align-self:start", 0);
    }
    nested_cost(false);
    nested_cost(true);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

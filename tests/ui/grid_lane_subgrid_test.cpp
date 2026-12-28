#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void columns() {
  const auto parent = parse_grid_template(
      "grid-template-columns:10px 20px [third] 30px;column-gap:6px").value();
  auto child = grid().grid_template(parse_grid_template(
      "grid-template-columns:subgrid repeat(auto-fill,[x]);grid-template-rows:subgrid").value())
      .child(div().col_start("third").h(12)).build();
  const GridLaneItem items[]{{parse_grid_placement("grid-column:2/span 2").value()}};
  const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
  const auto out = layout_grid_lane_subgrids(parent, items, {.available=72}, requests).value();
  const auto& sub = out.children.at(0);
  if (sub.columns.resolved_css() != "subgrid [x] [x] [x]" ||
      sub.columns.sizes != std::vector<float>{20, 30} || sub.rows.subgrid ||
      sub.rows.resolved_css() != "12px" || sub.box.size.width != 56)
    throw std::runtime_error("share actual lanes, not the stacking axis");
  grid_test::expect(child, 0, {{26, 0}, {30, 12}});
}

void reversed_rows() {
  const auto parent = parse_grid_template("grid-template-rows:20px 40px").value();
  const GridElement child(parse_grid_template(
      "grid-template:subgrid / subgrid [a] [b]; writing-mode:vertical-rl; direction:rtl").value());
  const GridLaneItem items[]{{parse_grid_placement("grid-row:1 / -1").value()}};
  const GridLaneSubgrid requests[]{{0, child}};
  const auto result = layout_grid_lane_subgrids(parent, items, {.columns=false, .intrinsic=true},
                                                requests).value();
  const auto& sub = result.children.at(0);
  if (sub.rows.resolved_css() != "none" || sub.columns.resolved_css() != "subgrid [a] [b] []" ||
      sub.columns.sizes != std::vector<float>{40, 20} || sub.box.size.height != 60)
    throw std::runtime_error("orthogonal lane sharing");
  if (layout_grid_lane_subgrids(parent, {}, {}, requests))
    throw std::runtime_error("missing lane accepted");
  const GridLaneSubgrid twice[]{{0, child}, {0, child}};
  if (layout_grid_lane_subgrids(parent, items, {}, twice))
    throw std::runtime_error("duplicate lane request accepted");
}

void positioned_line_directions() {
  const auto positioned = [](std::string_view css) {
    return div().absolute().inset({}).grid_placement(parse_grid_placement(css).value());
  };
  // Grid 2 §9: first match corresponding physical lines, then add local
  // names. Opposite inline directions never reverse horizontal-tb rows.
  auto parent = parse_grid_template(
      "grid-template-rows:[x] 7px [x] 11px [x] 13px [x mark] 17px [x] 19px 23px").value();
  auto sub = parse_grid_template("grid:subgrid [x] [] [] [] [mark] / auto").value();
  const GridLaneItem items[]{{parse_grid_placement("grid-row:2 / span 5").value()}};
  for (bool rtl : {false, true}) {
    sub.rtl = rtl;
    parent.rtl = !rtl;
    auto child = grid().grid_template(sub).w(12)
        .child(positioned("grid-row:x -1"))
        .child(positioned("grid-row:mark / span mark"))
        .child(positioned("grid-row:mark / mark 2")).build();
    const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
    (void)layout_grid_lane_subgrids(parent, items, {.columns=false, .intrinsic=true}, requests).value();
    grid_test::expect(child, 0, {{0, 41}, {12, 42}});
    for (int i : {1, 2}) grid_test::expect(child, i, {{0, 24}, {12, 36}});
  }

  // On the inline axis, the inherited mark is local line 4, not 3.
  const auto cols = parse_grid_template(
      "grid-template-columns:7px 11px 13px [mark] 17px 19px 23px").value();
  auto child = grid().grid_template(parse_grid_template(
      "grid:auto / subgrid [] [] [] [] [mark];direction:rtl").value()).h(12)
      .child(positioned("grid-column:mark / span mark")).build();
  const GridLaneItem across[]{{parse_grid_placement("grid-column:2 / span 5").value()}};
  const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
  (void)layout_grid_lane_subgrids(cols, across, {.intrinsic=true}, requests).value();
  grid_test::expect(child, 0, {{11, 0}, {13, 12}});
}

void descendant_feedback() {
  const auto parent = parse_grid_template("grid-template-columns:repeat(auto-fill, auto)",
                                          {.profile = GridCssProfile::lanes}).value();
  auto child = grid().subgrid_cols().w(50).child(div().size(130, 10)).build();
  const GridLaneItem items[]{{{}, 100, 100}, {{}, 50, 50}};
  const GridLaneSubgrid requests[]{{1, grid_test::grid_node(child)}};
  const auto result = layout_grid_lane_subgrids(parent, items, {.available=600}, requests).value();
  if (result.lanes.tracks.resolved_css() != "150px 150px 150px 150px" ||
      result.children[0].columns.sizes != std::vector<float>{150})
    throw std::runtime_error("automatic subgrid does not size the intrinsic repeat");
}

void independent_candidates() {
  const auto parent = parse_grid_template("grid-template-columns:auto 200px").value();
  auto child = grid().grid_template(parse_grid_template(
      "grid-template-columns:subgrid;column-gap:100px").value())
      .child(div().col_start(2).size(100, 10)).build();
  GridLaneItem items[]{{parse_grid_placement("grid-column:span 2").value()}};
  const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
  auto out = layout_grid_lane_subgrids(parent, items, {.available=200}, requests).value();
  // The second local track contributes the item and half the gap even
  // to the first parent track. Its final placement is still local line 2.
  if (out.lanes.tracks.sizes != std::vector<float>{150, 200})
    throw std::runtime_error("automatic subgrid descendants must contribute independently");
  grid_test::expect(child, 0, {{200, 0}, {100, 10}});
  items[0].placement = parse_grid_placement("grid-column:1 / 3").value();
  out = layout_grid_lane_subgrids(parent, items, {.available=200}, requests).value();
  if (out.lanes.tracks.sizes != std::vector<float>{0, 200})
    throw std::runtime_error("a definite subgrid may not project into unrelated tracks");
}

void empty_edge_contributions() {
  // grid-lanes/subgrid/.../extra-margin-001 and -003. A definite
  // subgrid with a partial row of items still has a decorated edge.
  for (bool columns : {false, true}) {
    const auto parent = parse_grid_template(columns ? "grid-template-columns:auto auto"
                                                     : "grid-template-rows:auto auto").value();
    const auto local = parse_grid_template(columns ? "grid-template:auto / subgrid"
                                                    : "grid-template:subgrid / auto").value();
    auto child = grid().grid_template(local)
        .padding(columns ? EdgeSizes{.right=80} : EdgeSizes{.bottom=80})
        .child(div().size(10, 10)).build();
    const GridLaneItem items[]{{{}, 10, 10}, {{}, 10, 10},
        {parse_grid_placement(columns ? "grid-column:1 / 3" : "grid-row:1 / 3").value()}};
    const GridLaneSubgrid requests[]{{2, grid_test::grid_node(child)}};
    const auto out = layout_grid_lane_subgrids(
        parent, items, {.columns=columns, .intrinsic=true}, requests).value();
    if (out.lanes.tracks.sizes != std::vector<float>{10, 80})
      throw std::runtime_error("empty end edge shared its inset with the occupied track");
  }

  const auto parent = parse_grid_template("grid-template-columns:repeat(4,auto)").value();
  auto child = div().css_grid().subgrid_cols().pl(60)
      .child(div().size(10, 10).col_start(3))
      .child(div().size(10, 10).col_start(4)).build();
  const GridLaneItem items[]{{{}, 10, 10}, {parse_grid_placement("grid-column:1 / 5").value()}};
  const GridLaneSubgrid requests[]{{1, grid_test::grid_node(child)}};
  const auto out = layout_grid_lane_subgrids(parent, items, {.intrinsic=true}, requests).value();
  if (out.lanes.tracks.sizes != std::vector<float>{60, 10, 10, 10})
    throw std::runtime_error("start inset was spread across multiple empty tracks");
}

void intrinsic_row_precision() {
  auto child = div().css_grid().subgrid_rows()
      .child(div().overflow_hidden().child(div().size(50, 500))).build();
  const GridLaneItem items[]{{parse_grid_placement("grid-row:2").value()}};
  const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
  for (auto first : {70.1F, 70.9F}) {
    auto parent = GridTemplate::css();
    parent.rows = {GridTrack::px(first), GridTrack::auto_size()};
    const auto out = layout_grid_lane_subgrids(parent, items, {.columns=false, .intrinsic=true},
                                               requests).value();
    // A fractional neighbor rounds the aggregate down or up. Neither
    // case may change a max-content contribution on a shared track.
    if (out.lanes.tracks.sizes.at(1) != 500 || out.children.front().rows.sizes.at(0) != 500)
      throw std::runtime_error("rounded intrinsic total changed a shared row");
  }
}

void local_names() {
  const auto parent = parse_grid_template("grid-template-columns:20px [p] 40px").value();
  auto child = grid().grid_template(parse_grid_template(
      "grid-template-columns:subgrid [a] [b] [c]").value())
      .child(div().col_start("p").h(10)).build();
  const GridLaneItem items[]{{}};
  const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
  const auto result = layout_grid_lane_subgrids(parent, items, {.available=60}, requests).value();
  if (result.lanes.areas.front().span != 2 || !result.lanes.areas.front().automatic)
    throw std::runtime_error("default span of a lane subgrid");
  // Positive unknown names search implicit lines and are clamped to
  // the subgrid edge. A parent name on the first line must not leak.
  const auto named = parse_grid_template("grid-template-columns:[p] 20px 40px").value();
  (void)layout_grid_lane_subgrids(named, items, {.available=60}, requests).value();
  grid_test::expect(child, 0, {{20, 0}, {40, 10}});
}
} // namespace

int main() {
  try {
    columns();
    reversed_rows();
    positioned_line_directions();
    descendant_feedback();
    independent_candidates();
    empty_edge_contributions();
    intrinsic_row_precision();
    local_names();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

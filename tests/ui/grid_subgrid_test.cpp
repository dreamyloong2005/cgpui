#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using T = GridTrack;

void nested_axes() {
  auto root = grid().grid_template({
      .columns = {T::px(20), T::px(40), T::fr()},
      .rows = {T::px(10), T::fr()}, .column_names = {{}, {}, {"panel"}}})
      .size(180, 80).column_gap(10).row_gap(6)
      .child(grid().subgrid_cols().subgrid_rows()
             .col_start(2).col_span(2).row_span_full()
             .child(div().col_start("panel").row_start(2))
             .child(div().col_start(99).row_start(1))
             .child(div().col_start(1).row_start(2))).build();
  (void)root->layout({});
  const auto& nested = grid_test::grid_node(root).children()[0];
  expect(root, 0, {{30, 0}, {150, 80}});
  expect(nested, 0, {{80, 16}, {100, 64}});
  expect(nested, 1, {{80, 0}, {100, 10}});
  expect(nested, 2, {{30, 16}, {40, 64}});
}

void feedback() {
  auto g = grid().grid_cols({T::auto_size(), T::fr()}).w(200).column_gap(10)
      .child(grid().subgrid_cols().col_span_full().column_gap(4)
          .child(div().size(53, 12)).child(div().size(20, 12)))
      .child(div().h(9)).child(div().h(9)).build();
  (void)g->layout({});
  const auto& shared = grid_test::grid_node(g).children()[0];
  expect(g, 1, {{0, 12}, {50, 9}});
  expect(g, 2, {{60, 12}, {140, 9}});
  expect(shared, 0, {{0, 0}, {53, 12}});
  expect(shared, 1, {{57, 0}, {143, 12}});
}

void row_feedback() {
  auto g = grid().grid_cols(2).w(120).row_gap(4).grid_rows({T::auto_size(), T::auto_size()})
      .child(grid().subgrid_rows().row_span_full().col_start(1)
          .child(div().h(31)).child(div().h(20)))
      .child(div().h(10)).child(div().h(14)).build();
  const auto output = g->layout({});
  if (output.size.height != 55) throw std::runtime_error("subgrid row feedback");
  expect(g, 1, {{60, 0}, {60, 31}});
  expect(g, 2, {{60, 35}, {60, 20}});
}

// WPT sibling-nested-subgrids-overflow-hidden-contribution.html, reduced
// to two identical fixed spans separated by an unrelated large track.
void fractional_gutters() {
  auto g = grid().grid_cols({T::px(40)}).row_gap(16)
      .grid_rows({T::px(20.2F), T::px(40), T::px(1000), T::px(20.2F), T::px(40)})
      .child(grid().subgrid_rows().row_start(1).row_span(2).row_gap(0)
          .child(div().row_start(2)))
      .child(grid().subgrid_rows().row_start(4).row_span(2).row_gap(0)
          .child(div().row_start(2))).build();
  (void)g->layout({});
  for (const auto& sub : grid_test::grid_node(g).children()) {
    const auto& leaf = grid_test::grid_node(sub).children().at(0);
    if (leaf->layout_bounds().value().size.height != 48)
      throw std::runtime_error("subgrid gap depends on its position");
    if (sub->layout_bounds().value().size.height != 76.2F)
      throw std::runtime_error("grid span length depends on its position");
  }
}

void reduced_gap_edge_floor() {
  // WPT subgrid/item-percentage-height-001. During intrinsic sizing the
  // cyclic percentage contributes zero. A smaller inner gap adds -10px
  // to each interior edge, but cannot consume the 5px of outer padding.
  auto root = grid().size(100, 300).grid_cols({T::px(100)})
      .grid_rows({T::auto_size(), T::auto_size()}).row_gap(60)
      .child(grid().subgrid_rows().row_span_full().row_gap(40).pt(5).pb(10)
          .child(div().w(100).h_pct(100).align_self(GridAlign::start))
          .child(div().size(100, 100).align_self(GridAlign::start))).build();
  (void)root->layout({});
  const auto& sub = grid_test::grid_node(root).children()[0];
  // Bases 5px and 100px leave 135px to distribute evenly.
  expect(sub, 0, {{0, 5}, {100, 77.5F}});
  expect(sub, 1, {{0, 122.5F}, {100, 100}});
}

void reversed_feedback() {
  auto g = grid().grid_template({.columns = {T::auto_size(), T::auto_size()},
      .rows = {T::px(20), T::px(10)}, .column_names = {{}, {"split"}}})
      .column_gap(10)
      .child(grid().grid_template({.rtl = true, .subgrid_columns = true})
          .col_span_full().row_start(1)
          .child(div().size(70, 10)).child(div().size(20, 10).col_start("split")))
      .child(div()).child(div()).build();
  (void)g->layout({});
  expect(g, 1, {{0, 20}, {20, 10}});
  expect(g, 2, {{30, 20}, {70, 10}});
  const auto& nested = grid_test::grid_node(g).children()[0];
  expect(nested, 0, {{30, 0}, {70, 20}});
  expect(nested, 1, {{0, 0}, {20, 20}});
}

void orthogonal() {
  auto g = grid().grid_template({.columns = {T::auto_size(), T::auto_size()},
      .rows = {T::px(10), T::px(20)}, .column_names = {{}, {"split"}},
      .row_names = {{}, {"middle"}}}).column_gap(5).row_gap(3)
      .child(grid().grid_template({.writing_mode = GridWritingMode::vertical_rl,
          .rtl = true, .subgrid_columns = true, .subgrid_rows = true})
          .col_span_full().row_span_full()
          .child(div().size(55, 20).col_start(1).row_start(1))
          .child(div().size(25, 10).col_start("middle").row_start("split"))).build();
  (void)g->layout({});
  const auto& nested = grid_test::grid_node(g).children()[0];
  expect(nested, 0, {{30, 13}, {55, 20}});
  expect(nested, 1, {{0, 0}, {25, 10}});
}

void forced_stretch() {
  auto g = div().css_grid().grid_cols({T::px(40), T::px(60)}).grid_rows({T::px(50)})
      .w(160).justify_content(GridDistribution::space_between)
      .child(grid().subgrid_cols().subgrid_rows().col_span_full()
          .size(5, 5).max_size({6, 6}).justify_self(GridAlign::end)
          .align_self(GridAlign::center).pl(3).pr(7).border_1()
          .child(div()).child(div())).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {160, 50}});
  const auto& nested = grid_test::grid_node(g).children()[0];
  expect(nested, 0, {{4, 1}, {36, 48}});
  expect(nested, 1, {{100, 1}, {52, 48}});
}

void automatic_spans() {
  const GridTemplate sub{.column_names = {{"first"}, {}, {"last"}}, .subgrid_columns = true};
  auto g = grid().grid_cols({T::repeat(5, T::px(10))}).grid_rows({T::px(10)})
      .child(grid().grid_template(sub))
      .child(grid().grid_template(sub).col_span(1))
      .child(grid().subgrid_cols().grid_areas({"a b"}))
      .child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {20, 10}});
  expect(g, 1, {{20, 0}, {10, 10}});
  expect(g, 2, {{30, 0}, {10, 10}});
  expect(g, 3, {{40, 0}, {10, 10}});
}

void subgrid_area_spans() {
  // A two-row local area cannot create a second shared row. The item
  // still spans the entire independently sized column axis.
  auto g = div().css_grid().grid_cols({T::px(80)}).grid_rows({T::px(25), T::px(45)})
      .child(div().css_grid().subgrid_rows().grid_areas({"a a", "a a"})
          .child(div().grid_area("a")))
      .child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {80, 25}});
  expect(grid_test::grid_node(g).children()[0], 0, {{0, 0}, {80, 25}});
  expect(g, 1, {{0, 25}, {80, 45}});

  // Line lists still supply the default, and author placement wins over
  // both that default and the local area's dimensions.
  const auto sub = parse_grid_template(
      "grid-template-columns:subgrid [first] [] [last];grid-template-areas:\"a a a a\"").value();
  auto root = div().css_grid().grid_cols({T::repeat(6, T::px(10))}).grid_rows({T::px(15)})
      .child(grid().grid_template(sub).col_start(1).row_start(1))
      .child(grid().grid_template(sub).col_start(3).col_span(1).row_start(1))
      .child(grid().grid_template(sub).col_start(4).col_end(7).row_start(1)).build();
  (void)root->layout({});
  expect(root, 0, {{0, 0}, {20, 15}});
  expect(root, 1, {{20, 0}, {10, 15}});
  expect(root, 2, {{30, 0}, {30, 15}});
}

void clamp_crossing_range() {
  auto g = grid().grid_cols({T::repeat(3, T::px(20))}).grid_rows({T::px(12)})
      .child(grid().subgrid_cols().subgrid_rows().col_span_full()
          .child(div().col_start(-6).col_end(4).row_start(1))
          .child(div().col_start(-8).col_end(-6).row_start(1))
          .child(div().col_start(6).col_end(8).row_start(1))).build();
  (void)g->layout({});
  const auto& nested = grid_test::grid_node(g).children()[0];
  expect(nested, 0, {{0, 0}, {60, 12}});
  expect(nested, 1, {{0, 0}, {20, 12}});
  expect(nested, 2, {{40, 0}, {20, 12}});
}

void repeated_names() {
  auto g = grid().grid_cols({T::repeat(4, T::px(20))}).grid_rows({T::px(10)})
      .child(grid().grid_template({.column_names = {{"first"}, {"last"}},
          .subgrid_columns = true, .subgrid_rows = true,
          .column_repeats = {{.before = 1, .names = {{"next"}}, .mode = T::Repeat::fill}}})
          .col_span_full().child(div().col_start("next", 2).col_end("last"))).build();
  (void)g->layout({});
  expect(grid_test::grid_node(g).children()[0], 0, {{40, 0}, {40, 10}});
}

// CSS Grid Level 2 §9: info starts outside the inner subgrid, but its
// generated start name is re-created on the first line of the overlap.
void partial_areas() {
  auto g = grid().grid_template({.columns = {T::px(20), T::px(30), T::px(40), T::px(50)},
      .rows = {T::px(10)}, .areas = {"gutter info info photos"},
      .column_names = {{"outer-edge"}, {"main-start"}, {"center"}, {}, {"main-end"}}})
      .child(grid().subgrid_cols().subgrid_rows().col_start("main-start").col_end("main-end")
          .child(grid().subgrid_cols().subgrid_rows().col_start("center").col_end(-1)
              .child(div().grid_area("info")).child(div().grid_area("photos")))).build();
  (void)g->layout({});
  const auto& middle = grid_test::grid_node(g).children()[0];
  const auto& inner = grid_test::grid_node(middle).children()[0];
  expect(inner, 0, {{50, 0}, {40, 10}});
  expect(inner, 1, {{90, 0}, {50, 10}});
}

// A named region can intersect the subgrid's columns even when the item
// is in the next row. Its generated lines are scoped axis by axis.
void projected_area_edges() {
  for (bool shared_rows : {false, true}) {
    auto outer = parse_grid_template("grid:10px 15px / repeat(5, 20px);"
                                     "grid-template-areas:'. a a a a' '. . . . .'").value();
    auto inner = parse_grid_template(shared_rows ? "grid:subgrid / subgrid" : "grid:auto / subgrid").value();
    auto root = grid().grid_template(outer)
        .child(grid().grid_template(inner).col_start(3).col_span(3).row_start(2)
            .child(div().col_start("a-start").col_end("a-end"))).build();
    const auto layout = grid_test::grid_node(root).layout_grid({});
    expect(grid_test::grid_node(root).children()[0], 0, {{40, 10}, {60, 15}});
    if (layout.subgrids.at(0).columns.resolved_css() != "subgrid [] [] [] []")
      throw std::runtime_error("implicit area names leaked into the CSSOM");
  }
}

void nested_baselines() {
  for (bool last : {false, true}) {
    auto inner = div().css_grid().grid_cols({T::repeat(3, T::px(20))})
        .grid_rows({T::repeat(2, T::px(45))}).p(5).align_items(GridAlign::baseline)
        .child(div().h(20).align_self(GridAlign::start)).child(div().h(10))
        .child(div().h(30)).child(div().h(15)).child(div().h(35))
        .child(div().h(25).align_self(GridAlign::start)).build();
    auto g = div().css_grid().grid_cols({T::px(20), T::px(70)})
        .align_items(last ? GridAlign::last_baseline : GridAlign::baseline)
        .child(div().h(10)).child(std::move(inner)).build();
    (void)g->layout({});
    expect(g, 0, {{0, last ? 75.0F : 25.0F}, {20, 10}});
    expect(g, 1, {{20, 0}, {70, 100}});
  }
  // No group: use the first item in grid order, not the first child.
  auto g = div().css_grid().grid_cols({T::px(20), T::px(70)})
      .align_items(GridAlign::baseline).child(div().h(10))
      .child(div().css_grid().grid_cols(2).p(5)
          .child(div().col_start(2).row_start(1).h(35))
          .child(div().col_start(1).row_start(1).h(17))).build();
  (void)g->layout({});
  expect(g, 0, {{0, 12}, {20, 10}});
}

void exported_baselines() {
  auto g = div().css_grid().grid_cols({T::px(40), T::px(40)})
      .grid_rows({T::px(40), T::px(50)}).pt(5)
      .child(div().h(10)).child(div().h(25).align_self(GridAlign::baseline))
      .child(div().h(22).align_self(GridAlign::last_baseline)).child(div().h(12)).build();
  const auto& node = grid_test::grid_node(g);
  if (node.block_baseline()) throw std::runtime_error("baseline before layout");
  (void)g->layout({});
  g->offset_layout({80, 60});
  if (node.block_baseline() != 30 || node.block_baseline(true) != 95)
    throw std::runtime_error("singleton row baseline relative to local margin box");
  auto span = div().css_grid().grid_cols(2).grid_rows({T::px(40), T::px(50)})
      .child(div().h(10))
      .child(div().h(22).row_span(2).align_self(GridAlign::last_baseline)).build();
  (void)span->layout({});
  if (grid_test::grid_node(span).block_baseline() != 10)
    throw std::runtime_error("last baseline across two rows affected first row");
  auto empty = grid().grid_rows({T::px(30)}).build();
  (void)empty->layout({});
  if (grid_test::grid_node(empty).block_baseline() ||
      grid_test::grid_node(empty).block_baseline(true))
    throw std::runtime_error("empty grid must leave synthesis to the caller");
}

void shared_baselines() {
  for (bool sideways : {false, true}) {
    auto t = parse_grid_template(
        "grid:80px / 50px 50px;writing-mode:vertical-lr;text-orientation:sideways").value();
    auto nested = parse_grid_template(
        "grid:subgrid / 50px;writing-mode:vertical-lr;text-orientation:sideways").value();
    if (!sideways) t.text_orientation = nested.text_orientation = GridTextOrientation::mixed;
    auto root = grid().grid_template(t)
        .child(div().align_self(GridAlign::baseline).w(20))
        .child(grid().grid_template(nested).pl(10)
            .child(div().align_self(GridAlign::baseline).w(40))).build();
    (void)root->layout({});
    expect(root, 0, {{sideways ? 10.0F : 20.0F, 0}, {20, 50}});
    expect(grid_test::grid_node(root).children()[1], 0, {{10, 50}, {40, 50}});
    t.columns = {T::px(120)};
    t.rows = {T::px(20), T::px(20)};
    t.justify_items = GridAlign::last_baseline;
    auto along_inline = grid().grid_template(t).child(div().h(30)).child(div().h(10)).build();
    (void)along_inline->layout({});
    expect(along_inline, 0, {{0, 90}, {20, 30}});
    expect(along_inline, 1, {{20, sideways ? 110.0F : 100.0F}, {20, 10}});
  }
  for (const bool fixed : {false, true}) {
    auto g = div().css_grid().grid_cols(2).w(100)
        .grid_rows({fixed ? T::px(50) : T::auto_size()})
        .child(div().align_self(GridAlign::baseline).size(12, 30))
        .child(div().css_grid().subgrid_rows().pt(3).pb(4)
            .child(div().css_grid().subgrid_rows()
                .child(div().align_self(GridAlign::baseline).size(12, 10)))).build();
    const auto size = g->layout({}).size;
    if (size.height != (fixed ? 50 : 34))
      throw std::runtime_error("shared baseline shim not included in row size");
    const auto& sub = grid_test::grid_node(g).children()[1];
    expect(grid_test::grid_node(sub).children()[0], 0, {{50, 20}, {12, 10}});
  }
  auto g = div().css_grid().grid_cols(2).w(100).align_items(GridAlign::baseline)
      .child(div().size(12, 10))
      .child(div().css_grid().subgrid_rows().pt(4)
          .child(div().align_self(GridAlign::baseline).size(12, 30))).build();
  (void)g->layout({});
  expect(g, 0, {{0, 24}, {12, 10}});
}

void empty_edges() {
  auto g = grid().grid_cols({T::px(5), T::auto_size(), T::auto_size(), T::px(5)})
      .grid_rows({T::px(10)})
      .child(grid().subgrid_cols().col_span_full().px(25)
          .child(div().size(40, 10).col_start(2))
          .child(div().size(30, 10).col_start(3))).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {120, 10}});
  const auto& nested = grid_test::grid_node(g).children()[0];
  expect(nested, 0, {{5, 0}, {60, 10}});
  expect(nested, 1, {{65, 0}, {50, 10}});
}

// Geometry of WPT css/css-grid/subgrid/subgrid-no-items-on-edges-001.html.
void empty_nested_boxes() {
  const auto subgrid = [] {
    return grid().subgrid_cols().subgrid_rows().col_span_full().row_span_full()
        .padding({11, 7, 20, 13}).border_width({14, 18, 5, 12});
  };
  auto g = grid().grid_cols({T::repeat(5, T::auto_size())})
      .grid_rows({T::repeat(3, T::auto_size())})
      .child(subgrid().child(subgrid())).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {100, 100}});
  expect(grid_test::grid_node(g).children()[0], 0, {{25, 25}, {50, 50}});
}

void decorated_unoccupied_rows() {
  // WPT subgrid/grid-gap-002: two occupied rows and three empty rows.
  // Only the occupied rows absorb the half-gaps next to each item.
  auto root = div().css_grid().grid_rows({T::repeat(5, T::auto_size())})
      .child(div().css_grid().row_span_full().subgrid_rows().row_gap(10)
          .border_width({.bottom=40})
          .child(div().size(24, 24)).child(div().size(24, 24))).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  if (layout.rows.sizes != std::vector<float>{29, 34, 0, 0, 40})
    throw std::runtime_error("empty edge counted a spurious half-gap: " + layout.rows.resolved_css());
}

void empty_track_edges() {
  auto root = grid().grid_cols({T::repeat(5, T::auto_size())}).column_gap(4)
      .grid_rows({T::repeat(3, T::auto_size())}).row_gap(2)
      .child(grid().grid_template({.rtl = true, .subgrid_columns = true, .subgrid_rows = true})
          .col_start(2).col_span(3).row_span_full().column_gap(16).row_gap(20)
          .padding({7, 13, 17, 11})).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  // The logical first column is on the right. Physical padding must
  // land on the matching edge, with neither adjacent track affected.
  if (layout.columns.sizes != std::vector<float>{0, 17, 12, 19, 0} ||
      layout.rows.sizes != std::vector<float>{16, 18, 26})
    throw std::runtime_error("empty subgrid edges lost their track or gutter");
  auto single = grid().grid_cols({T::auto_size()}).column_gap(4)
      .child(grid().subgrid_cols().column_gap(30).pl(7).pr(3)).build();
  if (single->layout({}).size.width != 10)
    throw std::runtime_error("one shared track has no interior half-gap");
}

void empty_lane_edges() {
  // WPT grid-lanes/subgrid, grid-gap-013 and extra-margin-005.
  // Automatic placement broadcasts the largest individual contribution;
  // definite placement preserves the local edge and interior tracks.
  const auto check = [](const AnyElement& child, std::string_view css,
                        std::vector<float> local, float largest) {
    const auto parent = parse_grid_template(css).value();
    const GridLaneSubgrid requests[]{{0, grid_test::grid_node(child)}};
    for (bool automatic : {false, true}) {
      GridLaneItem item;
      item.placement.column.span = static_cast<int>(local.size());
      if (!automatic) item.placement.column.start = 1;
      const auto result = layout_grid_lane_subgrids(
          parent, std::span(&item, 1), {.intrinsic = true}, requests).value();
      const auto expected = automatic ? std::vector<float>(local.size(), largest) : local;
      if (result.lanes.tracks.sizes != expected)
        throw std::runtime_error("incorrect empty lane tracks: " + result.lanes.tracks.resolved_css());
    }
  };
  check(grid().subgrid_cols().column_gap(100)
            .child(grid().subgrid_cols().col_span_full().column_gap(100)).build(),
        "grid-template-columns:auto auto auto;column-gap:20px", {40, 80, 40}, 80);
  const auto padded = [] {
    return grid().subgrid_cols().padding({11, 7, 20, 13}).border_width({14, 18, 5, 12});
  };
  check(padded().child(padded().col_span_full()).build(),
        "grid-template-columns:repeat(5,auto)", {50, 0, 0, 0, 50}, 50);
}

} // namespace

int main() {
  try {
    nested_axes();
    feedback();
    row_feedback();
    fractional_gutters();
    reduced_gap_edge_floor();
    reversed_feedback();
    orthogonal();
    forced_stretch();
    automatic_spans();
    subgrid_area_spans();
    clamp_crossing_range();
    repeated_names();
    partial_areas();
    projected_area_edges();
    nested_baselines();
    exported_baselines();
    shared_baselines();
    empty_edges();
    empty_nested_boxes();
    decorated_unoccupied_rows();
    empty_track_edges();
    empty_lane_edges();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

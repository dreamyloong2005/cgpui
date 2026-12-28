#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void inherited_stacking_axis() {
  const auto lanes = parse_grid_template("display:grid-lanes;grid-template-rows:80px",
                                        {.profile=GridCssProfile::lanes}).value();
  const auto subgrid = parse_grid_template(
      "display:grid;grid:subgrid / auto;writing-mode:vertical-rl;direction:rtl").value();
  const auto placement = parse_grid_placement("grid-row:6 x / span 4;grid-column:1").value();
  auto root = grid().grid_template(lanes)
      .child(grid().grid_template(subgrid).row_start(1)
          .child(div().w(10).grid_placement(placement))
          .child(div().w(20).grid_placement(placement))).build();
  const auto& grid = grid_test::grid_node(root);
  const auto frame = grid.layout_grid({});
  const auto& nested = frame.subgrids.at(0);
  if (frame.columns.resolved_css() != "none" || frame.rows.resolved_css() != "80px" ||
      nested.rows.resolved_css() != "none" || nested.columns.resolved_css() != "80px" ||
      nested.box.size.width != 30)
    throw std::runtime_error("orthogonal stacking axis exposed implicit Grid tracks");
  grid_test::expect(grid.children()[0], 0, {{20, 0}, {10, 80}});
  grid_test::expect(grid.children()[0], 1, {{0, 0}, {20, 80}});
}

void shared_normal_ratio() {
  auto t = parse_grid_template("display:grid-lanes;grid-template-rows:200px",
                               {.profile=GridCssProfile::lanes}).value();
  for (auto line : {"", "grid-row:1"}) {
    auto root = grid().grid_template(t).w(100)
        .child(grid().grid_template(parse_grid_template("grid:subgrid / auto 10px").value())
            .grid_placement(parse_grid_placement(line).value())
            .child(div().grid_placement(parse_grid_placement("aspect-ratio:1;min-width:0;min-height:0").value()))
            .child(div())).build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    const auto& child = frame.subgrids.at(0);
    if (child.columns.resolved_css() != "90px 10px")
      throw std::runtime_error("row transfer became mandatory stretch: " + child.columns.resolved_css());
  }
}

void stretched_snapshot() {
  const auto lanes = parse_grid_template("display:grid-lanes;grid-template-columns:subgrid",
                                          {.profile=GridCssProfile::lanes}).value();
  auto p = parse_grid_placement("align-self:stretch").value();
  p.breaks.before = GridBreak::page;
  auto root = div().css_grid().grid_cols({GridTrack::px(80)}).grid_rows({GridTrack::px(100)})
      .child(grid().grid_template(lanes)
          .child(grid().grid_template(parse_grid_template("grid-template-columns:subgrid").value())
              .grid_placement(p).child(div().h(15))))
      .build();
  const auto& node = grid_test::grid_node(root);
  const auto& child = node.children().front();
  (void)node.layout({});
  grid_test::expect(child, 0, {{0,0}, {80,100}});
  const auto frame = node.layout_grid({});
  const auto& subgrid = frame.subgrids.at(0);
  const auto& snapshot = subgrid.subgrids.at(0);
  grid_test::expect(child, 0, {{0,0}, {80,100}});
  if (snapshot.box.size.height != 100 || snapshot.columns.sizes != std::vector<float>{80})
    throw std::runtime_error("stretched subgrid captured its earlier lane measurement");
  const auto& b = subgrid.item_breaks.at(0);
  if (b.row_start < 0 || b.row_end > subgrid.rows.sizes.size() ||
      b.column_start != 0 || b.column_end != 1)
    throw std::runtime_error("unplaced lane break range in shared snapshot");
}

void ratio_change() {
  const auto lanes = parse_grid_template("display:grid-lanes;grid-template-columns:subgrid",
                                         {.profile=GridCssProfile::lanes}).value();
  auto root = div().css_grid().grid_cols({GridTrack::max_content()})
      .child(grid().grid_template(lanes).h(100).child(div().style(Style{}.with_height_percent(100))
          .grid_placement(parse_grid_placement("aspect-ratio:2;justify-self:start;min-width:0px").value())))
      .build();
  const auto& node = grid_test::grid_node(root);
  const auto& leaf = grid_test::grid_node(node.children().front()).children().front();
  for (float ratio : {2.F, 1.F, 0.5F, 2.F}) {
    auto p = leaf->grid_placement();
    p.aspect_ratio = GridAspectRatio{ratio, 1};
    leaf->set_grid_placement(std::move(p));
    const auto frame = node.layout_grid({});
    if (frame.columns.sizes != std::vector<float>{100 * ratio})
      throw std::runtime_error("stale ratio after relayout: " + frame.columns.resolved_css());
  }
}

void candidate_ranges() {
  for (bool rtl : {false, true}) {
    auto t = parse_grid_template("display:grid-lanes;grid-template-columns:subgrid",
                                 {.profile=GridCssProfile::lanes}).value();
    auto inner = parse_grid_template("grid-template-columns:subgrid").value();
    inner.rtl = rtl;
    auto root = div().css_grid().grid_cols({GridTrack::repeat(3, GridTrack::max_content())})
        .child(grid().grid_template(t).col_span_full()
            .child(grid().grid_template(inner).col_span(2)
                .child(div().size(60, 20).col_start(2)))).build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    const auto expected = rtl ? std::vector<float>{60, 60, 0} : std::vector<float>{0, 60, 60};
    if (frame.columns.sizes != expected)
      throw std::runtime_error("nested candidate discarded its local displacement: " + frame.columns.resolved_css());
  }
}

void percentage_transfer() {
  for (bool lanes : {true, false}) {
    auto child = parse_grid_template(lanes ? "display:grid-lanes;grid-template-columns:subgrid"
                                           : "display:grid;grid-template-columns:subgrid",
                                     {.profile=GridCssProfile::lanes}).value();
    auto root = div().css_grid().h(160).grid_cols({GridTrack::max_content()})
        .child(grid().grid_template(child).style(Style{}.with_height_percent(50))
            .child(div().style(Style{}.with_height_percent(100))
                .grid_placement(parse_grid_placement("aspect-ratio:2;justify-self:start;min-width:0px").value())))
        .build();
    const auto frame = grid_test::grid_node(root).layout_grid({});
    if (frame.columns.sizes != std::vector<float>{160})
      throw std::runtime_error("missing subgrid block-size feedback: " + frame.columns.resolved_css());
    grid_test::expect(grid_test::grid_node(root).children()[0], 0, {{0, 0}, {160, 80}});
  }
}

void shared(bool rows) {
  const auto axis = rows ? "grid-template-rows:" : "grid-template-columns:";
  auto root = std::make_unique<GridElement>(parse_grid_template(
      std::string("display:inline-grid;gap:4px;") + axis + "40px 70px").value());
  auto lanes = std::make_unique<GridElement>(parse_grid_template(
      std::string("display:grid-lanes;fit-tolerance:0px;gap:4px;") + axis + "subgrid",
      {.profile=GridCssProfile::lanes}).value());
  lanes->set_grid_placement(parse_grid_placement(rows ? "grid-row:1/-1" : "grid-column:1/-1").value());
  for (float n : {60.F, 10.F, 15.F})
    lanes->children().push_back(rows ? div().w(n).build() : div().h(n).build());
  root->children().push_back(std::move(lanes));
  auto& child = root->children().front();
  for (bool snapshot : {false, true}) {
    const auto box = snapshot ? root->layout_grid({}).box : root->layout({});
    grid_test::expect(child, 2, rows ? Rect{{14,44},{15,70}} : Rect{{44,14},{70,15}});
    if ((rows ? box.size.width : box.size.height) != 60)
      throw std::runtime_error("ordinary Grid must use its lane child's packed stacking extent");
  }
  auto& last = grid_test::grid_node(child).children().back();
  last->set_grid_placement(parse_grid_placement(rows ? "grid-row:1" : "grid-column:1").value());
  const auto box = root->layout_grid({}).box;
  grid_test::expect(child, 2, rows ? Rect{{64,0},{15,40}} : Rect{{0,64},{40,15}});
  if ((rows ? box.size.width : box.size.height) != 79)
    throw std::runtime_error("lane assignment was not recomputed");
}
} // namespace

int main() {
  try {
    inherited_stacking_axis();
    shared(false);
    shared(true);
    percentage_transfer();
    candidate_ranges();
    ratio_change();
    shared_normal_ratio();
    stretched_snapshot();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

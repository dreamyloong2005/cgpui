#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void participation() {
  auto child = div().css_grid().size(100, 100).row_span(2).child(div().row_start(1)).build();
  auto& nested = dynamic_cast<GridElement&>(*child);
  auto top = div().css_grid().grid_template(parse_grid_template(
      "grid-template-rows:0px 100px;grid-template-columns:100px").value()).child(std::move(child)).build();
  for (auto rule : {"contain:layout", "contain:paint", "contain:strict", "contain:content",
                    "container-type:size", "container-type:inline-size", "contain:size style paint",
                    "contain:layout !important;contain:none"}) {
    nested.set_grid_template(parse_grid_template(std::string("grid-template-rows:subgrid;")+rule).value());
    const auto result = grid_test::grid_node(top).layout_grid({});
    if (!nested.grid_template().subgrid_rows || !result.subgrids.empty())
      throw std::runtime_error("containment must affect only used tracks");
    grid_test::expect(grid_test::grid_node(top).children().at(0), 0, {{}, {100, 100}});
  }
  for (auto rule : {"contain:none", "contain:size", "contain:style", "contain:inline-size style",
                    "contain:layout;contain:unset", "container-type:inline-size;container-type:normal"}) {
    nested.set_grid_template(parse_grid_template(std::string("grid-template-rows:subgrid;")+rule).value());
    const auto result = grid_test::grid_node(top).layout_grid({});
    if (result.subgrids.size() != 1 || !result.subgrids[0].rows.subgrid)
      throw std::runtime_error("expected inherited rows");
    grid_test::expect(grid_test::grid_node(top).children().at(0), 0, {{}, {100, 0}});
  }
}

void intrinsic() {
  auto root = div().css_grid().child(div().size(80, 90)).build();
  auto& grid = dynamic_cast<GridElement&>(*root);
  for (const auto& [css, expected] : std::initializer_list<std::pair<const char*, Size>>{
           {"contain:size", {}}, {"contain:strict;grid-template:20px / 40px", {40, 20}},
           {"contain:inline-size", {0, 90}}, {"container-type:inline-size", {0, 90}},
           {"contain:inline-size;writing-mode:vertical-rl", {80, 0}},
           {"contain:size;min-inline-size:max-content;min-block-size:min-content", {}},
           {"contain:inline-size;min-inline-size:min-content;min-block-size:max-content", {0, 90}},
           {"contain:size;grid-template:20px / 40px;min-inline-size:max-content", {40, 20}},
           {"contain:layout", {80, 90}}, {"contain:none", {80, 90}}}) {
    grid.set_grid_template(parse_grid_template(std::string("display:inline-grid;")+css).value());
    const auto result = grid.layout_grid({});
    if (result.box.size.width != expected.width || result.box.size.height != expected.height)
      throw std::runtime_error(std::string("incorrect containment extent: ")+css);
    if (result.columns.sizes.empty() || result.rows.sizes.empty())
      throw std::runtime_error("size containment suppressed actual child layout");
  }
}

void scroll_boundary() {
  auto child = div().css_grid().size(24, 15).child(div().size(80, 60)).build();
  auto& nested = dynamic_cast<GridElement&>(*child);
  auto parent = div().css_grid().size(30, 20).child(std::move(child)).build();
  for (const auto* mode : {"none", "layout", "paint", "strict", "none"}) {
    const auto t = parse_grid_template(std::string("contain:")+mode).value();
    nested.set_grid_template(t);
    auto size = grid_test::grid_node(parent).layout_grid({}).scroll_size;
    if (size.width != (t.containment.paint ? 30 : 80) ||
        size.height != (t.containment.paint ? 20 : 60))
      throw std::runtime_error(std::string("contained scroll extent: ")+mode);
  }
}

void paint_boundary() {
  auto root = div().css_grid().size(24, 15).grid_cols({GridTrack::px(80)})
      .child(div().size(80, 13).bg(rgb(0, 128, 0))).build();
  auto& grid = dynamic_cast<GridElement&>(*root);
  grid.children().front()->assign_id({54});
  for (const auto* mode : {"none", "layout", "paint", "content", "none"}) {
    auto t = parse_grid_template(std::string("grid-template-columns:80px;contain:")+mode).value();
    grid.set_grid_template(t);
    (void)grid.layout_grid({});
    PaintList ink;
    grid.paint(ink);
    const auto fills = ink.commands();
    if (fills.size() != 1 || fills[0].clip_rect.has_value() != t.containment.paint ||
        (fills[0].clip_rect && fills[0].clip_rect->size.width != 24) ||
        (grid.hit_test({50, 5}).value == 54) == t.containment.paint ||
        grid.hit_test({10, 5}).value != 54)
      throw std::runtime_error(std::string("contained paint or hit test: ")+mode);
  }
}
} // namespace

int main() {
  try {
    participation();
    intrinsic();
    paint_boundary();
    scroll_boundary();
    for (auto css : {"contain:style style", "contain:strict layout", "contain:size inline-size",
                     "contain:content size", "contain:none paint", "container-type:layout"})
      if (cgpui::parse_grid_template(css)) throw std::runtime_error("invalid containment accepted");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

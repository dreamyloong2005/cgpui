#include "grid_scene.hpp"

#include "cgpui/prelude.hpp"

namespace inspector {
using namespace cgpui;
namespace {
ElementBuilder tile(std::string_view name, Color fill) {
  return div().bg(fill).rounded(6).p(10).overflow_hidden()
      .child(label(name).font_size(14).foreground(rgb(237, 245, 255)).build());
}
} // namespace

GridScene::GridScene(bool rtl) : rtl_(rtl) {}

AnyElement GridScene::render(ViewContext& context) {
  using T = GridTrack;
  // Distributed row space makes the used separation distinct from the gap.
  return grid().key("grid").grid_template({
      .columns = {T::px(96), T::fr(3), T::fr(2)},
      .rows = {T::percent(36), T::percent(54)},
      .column_names = {{"rail"}, {"main"}, {"aside"}, {"end"}},
      .row_names = {{"top"}, {"body"}, {"bottom"}},
      .column_gap = 12, .row_gap = 8, .align_content = GridDistribution::space_between,
      .rtl = rtl_})
      .size(context.viewport_size).p(12).bg(rgb(16, 25, 42))
      .child(tile(rtl_ ? "Rail / RTL" : "Rail / LTR", rgb(49, 67, 104))
                 .col_start("rail").row_span_full())
      .child(grid().key("nested").grid_template({
          .column_names = {{"cards"}, {"notes"}, {"edge"}},
          .row_names = {{"header"}, {"detail"}, {"foot"}},
          .rtl = rtl_, .subgrid_columns = true, .subgrid_rows = true})
          .col_start("main").col_span(2).row_span_full()
          .child(tile("Subgrid", rgb(29, 105, 105)).col_start("cards").row_start("top"))
          .child(tile("Notes", rgb(63, 76, 141)).col_start("aside").row_start("top"))
          .child(tile("Body", rgb(39, 77, 101)).col_start("cards").row_start("detail"))
          .child(tile("Detail", rgb(82, 66, 128)).col_start("notes").row_start("detail")))
      .build();
}

void GridScene::paint(PaintList&, Size) {}
} // namespace inspector

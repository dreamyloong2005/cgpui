#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using T = GridTrack;

void flow() {
  for (auto dense : {false, true}) {
    auto r = grid().grid_cols(3).grid_rows(2).size(90, 40)
        .grid_auto_flow(dense ? GridAutoFlow::row_dense : GridAutoFlow::row)
        .child(div().col_span(2)).child(div().col_span(2)).child(div()).build();
    (void)r->layout({});
    expect(r, 2, {{60, dense ? 0.0F : 20.0F}, {30, 20}});
    auto c = grid().grid_rows(3).grid_cols(2).size(40, 90)
        .grid_auto_flow(dense ? GridAutoFlow::column_dense : GridAutoFlow::column)
        .child(div().row_span(2)).child(div().row_span(2)).child(div()).build();
    (void)c->layout({});
    expect(c, 2, {{dense ? 0.0F : 20.0F, 60}, {20, 30}});
  }
}

void names() {
  auto g = grid().size(120, 90).grid_cols(3).grid_rows(3)
      .grid_areas({"mast mast mast", "nav body body", "nav . ."})
      .child(div().grid_area("body").focusable())
      .child(div().grid_area("nav")).child(div().grid_area("mast"))
      .child(div().col_start("body-start").row_start(-2)).build();
  (void)g->layout({});
  expect(g, 0, {{40, 30}, {80, 30}});
  expect(g, 1, {{0, 30}, {40, 60}});
  expect(g, 2, {{0, 0}, {120, 30}});
  expect(g, 3, {{40, 60}, {40, 30}});
  auto lines = grid().grid_template({
      .columns = {T::repeat(4, T::fr())},
      .column_names = {{"a"}, {"b"}, {"a"}, {"a", "b"}, {"a"}}})
      .size(80, 10)
      .child(div().col_start("a", 2).col_end("a", -1).row_start(1))
      .child(div().col_start(1).col_span("b", 2).row_start(1)).build();
  (void)lines->layout({});
  expect(lines, 0, {{40, 0}, {40, 10}});
  expect(lines, 1, {{0, 0}, {60, 10}});
  auto implicit = grid().grid_areas({"x x", "y z"}).size(80, 40)
      .child(div().col_start(2)).child(div().grid_area("x")).build();
  (void)implicit->layout({});
  expect(implicit, 0, {{40, 20}, {40, 20}});
  if (valid_grid_areas({"a a", "a ."}) || valid_grid_areas({"a", ". b"}) ||
      !valid_grid_areas({"a a b", ". . b"})) throw std::runtime_error("areas");
}

void implicit_tracks() {
  auto g = grid().grid_cols({T::px(30)}).grid_auto_cols({T::px(10), T::px(20)})
      .grid_auto_rows({T::px(11), T::px(17)})
      .child(div().col_start(-3).row_start(1))
      .child(div().col_start(1).row_start(2))
      .child(div().col_start(3).row_start(3)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {20, 11}});
  expect(g, 1, {{20, 11}, {30, 17}});
  expect(g, 2, {{60, 28}, {20, 11}});
}

void order() {
  auto g = grid().grid_cols(2).grid_rows(1).size(50, 20)
      .child(div().grid_order(2)).child(div().grid_order(-1)).build();
  (void)g->layout({});
  expect(g, 0, {{25, 0}, {25, 20}});
  expect(g, 1, {{0, 0}, {25, 20}});
  auto overlay = grid().size(30, 30)
      .child(div().col_start(1).row_start(1).grid_order(2).bg(rgb(0, 255, 0)))
      .child(div().col_start(1).row_start(1).bg(rgb(0, 0, 255))).build();
  const auto& items = grid_test::grid_node(overlay).children();
  items[0]->assign_id({7});
  items[1]->assign_id({8});
  (void)overlay->layout({});
  PaintList list;
  overlay->paint(list);
  if (overlay->hit_test({4, 4}).value != 7 || list.commands().size() != 2 ||
      list.commands().back().solid_rect.color.g != 1) {
    throw std::runtime_error("order must agree across layout, paint and hit tests");
  }
  auto plain = div().size(40, 40)
      .child(div().absolute().grid_order(99).size(10, 10).bg(rgb(0, 255, 0)))
      .child(div().absolute().size(10, 10).bg(rgb(0, 0, 255))).build();
  (void)plain->layout({});
  PaintList normal;
  plain->paint(normal);
  if (normal.commands().size() != 2 || normal.commands().back().solid_rect.color.b != 1)
    throw std::runtime_error("grid ordering leaked into a non-grid container");
}

void positioned_paint_phase() {
  // CSS2 Appendix E: positioned descendants at stack level zero paint
  // above ordinary in-flow items, regardless of their document order.
  for (int kind = 0; kind < 3; ++kind) {
    auto front = div().col_start(1).row_start(1).size(30, 30).bg(rgb(0, 255, 0));
    if (kind == 0) front = std::move(front).absolute();
    if (kind == 1) front = std::move(front).relative();
    if (kind == 2) front = std::move(front).z_index(0).grid_placement({.order = -1})
                               .col_start(1).row_start(1);
    auto g = div().css_grid().size(30, 30)
        .child(std::move(front))
        .child(div().col_start(1).row_start(1).bg(rgb(255, 0, 0)))
        .child(div().absolute().z_index(-1).size(30, 30).bg(rgb(0, 0, 255))).build();
    grid_test::grid_node(g).children()[0]->assign_id({11});
    (void)g->layout({});
    PaintList list;
    g->paint(list);
    if (list.commands().size() != 3 || list.commands().front().solid_rect.color.b != 1 ||
        list.commands().back().solid_rect.color.g != 1 || g->hit_test({4, 4}).value != 11)
      throw std::runtime_error("positioned Grid item paint/hit order");
  }
}

} // namespace

int main() {
  try {
    flow();
    names();
    implicit_tracks();
    order();
    positioned_paint_phase();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

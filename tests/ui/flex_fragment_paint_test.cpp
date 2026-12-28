#include "flex_fragment_inside_axes.hpp"
#include "flex_fragment_inside_rows.hpp"
#include "flex_fragment_inside_rows_deep.hpp"
#include "flex_fragment_nested_parallel.hpp"
#include "flex_fragment_nested_edges.hpp"
#include "flex_fragment_nested_row.hpp"
#include "flex_fragment_nested_wrap.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

using flex_fragment_checks::sample;
using flex_fragment_checks::swatch;

void columns() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .wrap=FlexWrap::wrap, .row_gap=5});
  root.set_box_style(Style{}.with_preferred_size({100, 85}));
  for (int i = 0; i < 4; ++i) {
    auto item = swatch({50, 40}, i+1);
    if (!i) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    root.append_child(std::move(item));
  }
  (void)root.layout({});
  root.offset_layout({7, 11});
  const Rect sheet{{13, 15}, {100, 85}};
  for (int page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, sheet, 85, page).value();
    for (int y = -1; y <= 85; ++y) for (int x = -1; x <= 100; ++x) {
      int color = 0;
      if (x >= 0 && x < 50 && y >= 0 && y < 40) color = page+1;
      if (!page && x >= 50 && x < 100 && y >= 0 && y < 85) color = y < 40 ? 3 : y < 45 ? 0 : 4;
      if (sample(list, {13.5f+x, 15.5f+y}) != color)
        throw std::runtime_error("wrong parallel column ink at page " + std::to_string(page) +
                                 " x=" + std::to_string(x) + " y=" + std::to_string(y));
    }
  }
  PaintList list;
  if (paint_flex_fragment(root, list, sheet, 85, 2) || paint_flex_fragment(root, list, {}, 0, 0) ||
      paint_flex_fragment(root, list, sheet, 86, 0) || !list.commands().empty())
    throw std::runtime_error("invalid print request appended commands");
  paint_flex_fragment(root, list, sheet, 39, 0).value();
  if (!list.commands().empty()) throw std::runtime_error("deferred first fragment painted content");
  paint_flex_fragment(root, list, sheet, 40, 0).value();
  if (sample(list, {14, 59}) || sample(list, {14, 60}) != 1 || sample(list, {64, 99}) != 3)
    throw std::runtime_error("wrong remaining page area");
  list.fill_rect({{0, 0}, {2, 2}}, {1, 0, 0});
  if (sample(list, {1, 1}) != 8 || root.layout_bounds()->origin.x != 7 ||
      root.children()[1]->layout_bounds()->origin.y != 56)
    throw std::runtime_error("painting mutated layout or leaked a clip/transform");
}
} // namespace

int main() {
  try {
    columns();
    flex_fragment_checks::vertical_ink();
    flex_fragment_checks::inside_row();
    flex_fragment_checks::inside_column();
    flex_fragment_checks::inside_axes();
    flex_fragment_checks::inside_three_levels();
    flex_fragment_checks::inside_rows();
    flex_fragment_checks::independent_cuts();
    flex_fragment_checks::shorter_continuation(cgpui::Overflow::visible);
    flex_fragment_checks::shorter_continuation(cgpui::Overflow::hidden);
    flex_fragment_checks::inside_singleton_line();
    flex_fragment_checks::nested_parallel();
    flex_fragment_checks::nested_edges();
    flex_fragment_checks::nested_wraps();
    flex_fragment_checks::nested_row(cgpui::Overflow::visible);
    flex_fragment_checks::nested_row(cgpui::Overflow::hidden);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

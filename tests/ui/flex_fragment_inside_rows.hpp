#pragma once

#include "flex_fragment_inside.hpp"

namespace flex_fragment_checks {

inline void inside_rows() {
  FlexElement root(FlexStyle{.wrap=FlexWrap::wrap, .row_gap=4});
  root.set_box_style(Style{}.with_preferred_size({100, 64}));
  auto split = split_item();
  split->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  root.append_child(std::move(split));
  root.append_child(swatch({50, 45}, 3));
  root.append_child(swatch({100, 15}, 4));
  (void)root.layout({});
  root.offset_layout({11, 9});
  const auto plan = root.fragment_breaks().value();
  if (plan.rows.size() != 2 || !plan.columns.empty() || plan.points.size() != 1 ||
      plan.points[0].offset != 45 || plan.points[0].gutter != 4 ||
      plan.rows[0].items.size() != 2 || plan.rows[0].items[0].points.size() != 1 ||
      plan.rows[0].items[0].points[0].offset != 20 || !plan.rows[0].items[1].points.empty() ||
      plan.rows[1].start != 49 || plan.rows[1].items.size() != 1 ||
      plan.rows[1].items[0].children != std::vector<std::size_t>{2})
    throw std::runtime_error("wrong shared and item-local opportunities for wrapped rows");
  const auto flow = flex_fragment_flow(root, 64, 64).value();
  if (flow.page_count != 2 || flow.runs.size() != 3 ||
      flow.runs[2].first_page != 1 || flow.runs[2].first_offset != 24)
    throw std::runtime_error("wrapped row dropped an item's internal forced break");
  for (int page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{}, {100, 64}}, 64, page).value();
    for (int y = 0; y < 64; ++y) {
      const int tail = page && y >= 24 && y < 39 ? 4 : 0;
      if (sample(list, {5, y+.5f}) != (y < 20 ? page+1 : tail) ||
          sample(list, {55, y+.5f}) != (!page && y < 45 ? 3 : tail))
        throw std::runtime_error("wrapped continuation split a sibling or misplaced the following line");
    }
  }
  const auto deferred = flex_fragment_flow(root, 64, 44).value();
  if (deferred.page_count != 3 || deferred.runs.size() != 3 || deferred.runs.front().first_page != 1 ||
      deferred.runs.back().first_page != 2 || deferred.runs.back().first_offset != 24)
    throw std::runtime_error("first partial page consumed a non-fitting row");
  const auto short_pages = flex_fragment_flow(root, 38, 38).value();
  if (short_pages.page_count != 3 || short_pages.runs.size() != 3 || short_pages.runs.back().first_offset != 0 ||
      short_pages.runs.back().first_page != 2)
    throw std::runtime_error("line gap survived a natural page break");
  if (flex_fragment_flow(root, 64, 64, GridFragmentainer::column)->page_count != 1)
    throw std::runtime_error("page-only force escaped to a column host");
  root.children()[1]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  (void)root.layout({});
  const auto forced = flex_fragment_flow(root, 64, 64).value();
  if (forced.page_count != 3 || forced.runs.size() != 3 || forced.runs.front().fragments.size() != 2 ||
      !forced.runs.front().fragments.back().forced_after ||
      forced.runs.back().first_offset != 0 || forced.runs.back().first_page != 2)
    throw std::runtime_error("shared forced edge lost after independent continuation");
  root.children()[1]->set_grid_placement({});
  root.set_css_style({.wrap=FlexWrap::wrap_reverse, .row_gap=4});
  (void)root.layout({});
  for (int page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{}, {100, 64}}, 64, page).value();
    for (int y = 0; y < 64; ++y) {
      const int header = !page && y < 15 ? 4 : 0;
      const int left = page ? (y < 20 ? 2 : 0) : (y >= 19 && y < 39 ? 1 : header);
      if (sample(list, {5, y+.5f}) != left || sample(list, {55, y+.5f}) != (!page && y >= 19 ? 3 : header))
        throw std::runtime_error("reversed line order or nonzero page offset changed the item-local cut");
    }
  }
}

} // namespace flex_fragment_checks

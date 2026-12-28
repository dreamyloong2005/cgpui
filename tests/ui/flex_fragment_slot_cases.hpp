#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void slot_cases() {
  using namespace cgpui;
  FlexStyle css{.direction=FlexFlow::column, .row_gap=7};
  FlexElement column(css);
  if (column.fragment_breaks()) throw std::runtime_error("cannot fragment before layout");
  column.set_box_style(Style{}.with_preferred_size({90, 74}));
  for (int i = 0; i < 3; ++i) {
    auto item = std::make_unique<FixedSizeElement>(Size{90, 10.f * (i+1)});
    GridBreaks rules;
    if (i == 0) rules.after = GridBreak::avoid_page;
    if (i == 1) rules.before = GridBreak::column;
    if (i == 2) rules.before = GridBreak::page;
    item->set_grid_placement(GridPlacement{.breaks=rules});
    column.append_child(std::move(item));
  }
  for (auto direction : {FlexFlow::column, FlexFlow::column_reverse, FlexFlow::column}) {
    css.direction = direction;
    column.set_css_style(css);
    (void)column.layout({});
    column.offset_layout({17, 23});
    const bool reversed = direction == FlexFlow::column_reverse;
    const auto pages = column.fragment_breaks().value();
    const auto cols = column.fragment_breaks(GridFragmentainer::column).value();
    if (pages.points.size() != 2 || cols.points.size() != 2 ||
        pages.points[0].offset != (reversed ? 30 : 10) || pages.points[1].offset != (reversed ? 57 : 37) ||
        pages.points[0].gutter != 7 || pages.points[1].gutter != 7 ||
        pages.points[reversed].rule != FlexBreak::avoid || cols.points[reversed].rule != FlexBreak::force ||
        pages.points[!reversed].rule != FlexBreak::force || cols.points[!reversed].rule != FlexBreak::automatic)
      throw std::runtime_error("wrong block offset or target-specific break after relayout");
    const auto parts = flex_fragments(column, 100, 100, pages.points).value();
    if (parts.size() != 2 || !parts[0].forced_after || parts[1].block_offset != (reversed ? 37 : 44))
      throw std::runtime_error("forced break must discard exactly one gutter");
  }
  column.set_grid_placement(GridPlacement{.breaks={.inside=GridBreak::avoid_page}});
  (void)column.layout({});
  const auto points = column.fragment_breaks().value().points;
  const auto deferred = flex_fragments(column, 100, 30, points).value();
  if (deferred.size() != 3 || deferred.front().remaining != 74 || !deferred[1].forced_after)
    throw std::runtime_error("avoid on partially filled page must not suppress force");

  FlexElement row(FlexStyle{.wrap=FlexWrap::wrap_reverse, .row_gap=6,
                            .writing_mode=FlexWritingMode::vertical_rl});
  row.set_box_style(Style{}.with_preferred_size({66, 50}));
  for (float width : {40.f, 20.f}) {
    auto item = std::make_unique<FixedSizeElement>(Size{width, 50});
    if (width == 40) item->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::force}});
    row.append_child(std::move(item));
  }
  (void)row.layout({});
  const auto b = row.fragment_breaks().value();
  if (b.before != FlexBreak::force || b.after != FlexBreak::automatic ||
      b.points.size() != 1 || b.points[0].offset != 20 || b.points[0].gutter != 6)
    throw std::runtime_error("vertical wrap-reverse must propagate before reversing coordinates");
  const auto parts = flex_fragments(row, 40, 40, b.points).value();
  if (parts.size() != 2 || parts[0].clip.origin.x != 46 || parts[1].clip.origin.x != 0)
    throw std::runtime_error("vertical continuation lost physical block origin");
}
} // namespace flex_fragment_checks

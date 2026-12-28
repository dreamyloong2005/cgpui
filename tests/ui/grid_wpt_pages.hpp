#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// One paginated grid versus independent, explicitly page-separated grids.
// Leave the reference unfragmented: it must not share the test's cut logic.
inline std::string print_grid(const Request& r) {
  using namespace cgpui;
  const auto& host = r.boxes.front();
  const float page = r.context.viewport_height;
  const float indent = host.values.at("indent");
  float top = indent + host.values.at("caption");
  LayoutInput input;
  input.constraints.max_size.width = r.context.viewport_width - 2 * indent;
  Images images;
  std::string result;
  std::size_t index = 1;
  const bool separate = r.underlying == "separate";
  if (r.kind != "reftest" || (!separate && r.underlying != "continuous"))
    throw std::runtime_error("missing print mode");
  for (int n = 0; n < (separate ? 2 : 1); ++n) {
    const auto& block = r.boxes.at(index++);
    if ((block.get("new_page") != 0) != (n != 0) || !block.get("child_count"))
      throw std::runtime_error("unexpected print page boundary");
    GridElement grid(checked(parse_grid_template(block.tracks, r.context)));
    for (int i = 0; i < block.get("child_count"); ++i)
      grid.children().push_back(build_item(r, index, images));
    const auto state = grid.layout_grid(input);
    const auto emit = [&](Rect clip, bool slice) {
      PaintList list;
      const float dy = top - clip.origin.y;
      grid.place_layout({{indent, dy}, state.box.size});
      if (slice) list.push_clip({{indent + clip.origin.x, top}, clip.size});
      grid.paint(list);
      if (slice) list.pop_clip();
      if (!result.empty()) result += '|';
      result += paint_commands(list, images);
      top = 0;
    };
    if (separate) {
      if (state.box.size.height > page - top) throw std::runtime_error("reference overflowed page");
      emit(state.content, false);
    } else {
      for (const auto& fragment : checked(state.fragments(page, page - top)))
        emit(fragment.clip, true);
    }
  }
  if (index != r.boxes.size()) throw std::runtime_error("unused printed content");
  return result;
}

// Two balanced columns, normal 1em gap and an atomic inline grid.
// The unconstrained measurement precedes the balancing and fragmentation probe.
inline std::string tall_column(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (r.kind != "crash" || r.boxes.size() != 2 || b.get("column_count") != 2)
    throw std::runtime_error("invalid multicolumn trigger");
  GridElement root(checked(parse_grid_template(r.css, r.context)));
  const auto& leaf = r.boxes[1];
  auto label = std::make_unique<LabelElement>(r.to, Style{}.with_font_size(r.context.em));
  auto child = std::make_unique<StyledElement>(Style{}, std::move(label));
  child->set_grid_placement(checked(parse_grid_placement(leaf.css, r.context)));
  root.children().push_back(std::move(child));
  LayoutInput input;
  input.constraints.max_size.width = (b.values.at("available_width") - r.context.em) / b.get("column_count");
  const auto layout = root.layout_grid(input);
  const float block = layout.box.size.height;
  if (!(block > 0 && std::isfinite(block)) || layout.rows.sizes.size() != 1)
    throw std::runtime_error("invalid tall grid row");
  const float trial = block / b.get("column_count");
  (void)checked(layout.fragments(trial, trial, GridFragmentainer::column));
  // The unbreakable inline-level box sets the minimum balanced height.
  (void)checked(layout.fragments(block, block, GridFragmentainer::column));
  return {};
}

} // namespace grid_wpt

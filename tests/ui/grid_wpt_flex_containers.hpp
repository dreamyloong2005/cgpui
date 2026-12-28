#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_flex_item.hpp"

namespace grid_wpt {

inline std::string column_grid_item(Request r) {
  using namespace cgpui;
  if (r.boxes.size() != 4 || !(r.boxes[1].get("width") > 0) ||
      r.boxes[2].get("child_count") != 1 || r.boxes[2].get("width_percent") != 100)
    throw std::runtime_error("expected one full-width Grid in a flex column");
  auto& box = r.boxes[2];
  Images images;
  // A percentage basis is content while the column height is indefinite.
  // With one growing item it fills the final line. A zero min-height
  // suppresses the automatic minimum but does not erase the content basis.
  if (box.values.contains("basis_percent")) {
    if (box.get("basis_percent") || box.get("flex_grow") != 1 || box.values.contains("height"))
      throw std::runtime_error("unexpected column basis");
    std::size_t i = 2;
    auto probe = build_item(r, i, images);
    LayoutInput input;
    input.constraints.min_size.width = input.constraints.max_size.width = r.boxes[1].get("width");
    const float content = probe->layout(input).size.height;
    box.values["min_height"] = checked(grid_flex_hypothetical_size(
        probe->grid_placement(), GridFlexAxis::height, 0, content));
  } else if (box.get("flex_shrink", 1) || box.get("flex_grow") || !box.values.contains("height")) {
    throw std::runtime_error("expected an inflexible item");
  }
  auto column = std::make_unique<FlexElement>(FlexDirection::column);
  column->set_box_style(style_for(r.boxes[1]));
  column->set_align_items(AlignItems::stretch);
  std::size_t i = 2;
  auto grid = build_item(r, i, images);
  grid->set_flex_grow(box.get("flex_grow"));
  grid->set_flex_shrink(box.get("flex_shrink"));
  (void)grid->layout({}); // Prior intrinsic measurement must not leak into final layout.
  column->append_child(std::move(grid));
  GridElement outer(checked(parse_grid_template(r.css, r.context)), {.base=style_for(r.boxes.front())});
  outer.children().push_back(std::move(column));
  (void)outer.layout_grid({});
  return paint(outer, images);
}

// A zero-strut vertical-rl line, two atomic inline boxes, and one
// collapsible space. Grid supplies the available height in its feedback pass.
class VerticalFlexRun final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  VerticalFlexRun(const Box& a, const Box& b) : StyledElement(cgpui::Style{}) {
    for (const auto* atom : {&a, &b}) {
      children().push_back(std::make_unique<StyledElement>(style_for(*atom)));
      const auto size = children().back()->layout({}).size;
      longest_.width = std::max(longest_.width, size.width);
      longest_.height = std::max(longest_.height, size.height);
    }
  }
  float grid_min_content_width(cgpui::DpiScale) const override { return longest_.width; }
  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override { return longest_.height; }
  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto first = children()[0]->layout({}).size, last = children()[1]->layout({}).size;
    const auto step = first.height + measure_text(" ").logical_size.width;
    const bool wrap = step + last.height > input.constraints.max_size.height;
    const auto size = constrain_size({wrap ? first.width + last.width : longest_.width,
                                      wrap ? longest_.height : step + last.height}, input.constraints);
    set_layout_bounds({.size=size});
    children()[0]->place_layout({{size.width-first.width, 0}, first});
    children()[1]->place_layout({{size.width-last.width-(wrap ? first.width : 0), wrap ? 0 : step}, last});
    return {.size=size};
  }
 private:
  cgpui::Size longest_;
};

inline std::string orthogonal_grid_item(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes;
  if (b.size() != 6 || !b[0].get("hidden") || b[1].get("child_count") != 3)
    throw std::runtime_error("expected a clipped flex row");
  auto tracks = checked(parse_grid_template(b[1].tracks, r.context));
  auto style = style_for(b[1]);
  auto run = std::make_unique<VerticalFlexRun>(b[3], b[4]);
  run->set_grid_placement(checked(parse_grid_placement(b[2].css, r.context)));
  auto measure = tracks;
  measure.inline_sizing = GridSizing::min_content;
  GridElement probe(measure, {.base=style});
  probe.children().push_back(std::move(run));
  const auto content = probe.layout({}).size.width;
  style.min_size.width = checked(grid_flex_hypothetical_size({}, GridFlexAxis::width, 0, content));
  FlexElement row(FlexDirection::row);
  row.set_box_style(style_for(b[0]));
  row.set_align_items(AlignItems::stretch);
  auto grid = std::make_unique<GridElement>(tracks, StyleState{.base=style}, std::move(probe.children()));
  grid->set_flex_shrink(1);
  row.append_child(std::move(grid));
  const PaintLabel word(b[5]);
  auto peer = style_for(b[5]);
  peer.preferred_size = word.measure(word.text).logical_size;
  peer.min_size.width = peer.preferred_size.width; // One unbreakable word.
  row.append_child(std::make_unique<StyledElement>(peer));
  const auto frame = row.layout({}).size;
  if (row.children()[1]->layout_bounds()->origin.x < frame.width)
    throw std::runtime_error("flex text sibling visible in the clipped row");
  PaintList list;
  list.push_clip({{}, frame});
  row.paint(list);
  list.pop_clip();
  return paint_commands(list, {});
}

} // namespace grid_wpt

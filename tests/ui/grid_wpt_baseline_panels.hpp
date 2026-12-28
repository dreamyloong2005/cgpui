#pragma once

#include "grid_wpt_baseline_span.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Adjacent inline-blocks align their last line with the containing
// line's strut. No Grid measurement or placement is used for this reference.
inline void inline_reference(cgpui::StyledElement& root, const Box& b) {
  using namespace cgpui;
  const auto& style = root.style();
  const bool vertical = b.get("vertical");
  const auto font = measure_text(" ", {}, b.get("strut"));
  const float h = font.logical_size.height;
  const float a = font.line_metrics.baseline;
  float low = vertical ? h-a : a;
  float high = h-low;
  std::vector<float> baseline;
  for (const auto& child : root.children()) {
    const auto& span = dynamic_cast<const BaselineSpan&>(*child);
    const auto size = span.layout({}).size;
    const auto at = span.grid_baseline(size, {}, true, vertical).value();
    low = std::max(low, at);
    high = std::max(high, (vertical ? size.width : size.height)-at);
    baseline.push_back(at);
  }
  const auto& border = style.border_width;
  const auto& p = style.padding;
  float cursor = 0;
  std::size_t index = 0;
  for (const auto& child : root.children()) {
    const auto size = child->layout_bounds().value().size;
    const float delta = low - baseline[index++];
    child->place_layout({{border.left + p.left + (vertical ? delta : cursor),
                          border.top + p.top + (vertical ? cursor : delta)}, size});
    cursor += vertical ? size.height : size.width;
  }
  root.set_layout_bounds({{}, {border.left + p.left + (vertical ? low+high : cursor) + p.right + border.right,
                                border.top + p.top + (vertical ? cursor : low+high) + p.bottom + border.bottom}});
}

inline void baseline_leaves(cgpui::StyledElement& root, const Request& r, std::size_t first, std::size_t count) {
  if (!count || count > 12) throw std::runtime_error("invalid baseline panel size");
  for (auto i = first; i < first+count; ++i) {
    const auto& b = r.boxes.at(i);
    auto span = std::make_unique<BaselineSpan>(b);
    configure(*span, b, checked(cgpui::parse_grid_placement(b.css, r.context)));
    root.children().push_back(std::move(span));
  }
}

inline std::string baseline_panel(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (r.kind != "reftest") throw std::runtime_error("unexpected baseline request");
  PaintList list;
  if (r.property == "baseline-inline") {
    StyledElement root(style_for(b));
    baseline_leaves(root, r, 1, r.boxes.size()-1);
    inline_reference(root, b);
    root.paint(list);
  } else {
    GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
    baseline_leaves(root, r, 1, r.boxes.size()-1);
    const auto state = root.layout_grid({});
    if (!(state.box.size.width < 798 && state.box.size.height < 598))
      throw std::runtime_error("baseline float exceeds comparison tile");
    root.paint(list);
  }
  return paint_commands(list, {});
}

// A continuous Grid split into columns vs. two independent Grids with
// different border edges and zero-height, visibility:hidden rows.
inline std::string baseline_columns(const Request& r) {
  using namespace cgpui;
  const auto& host = r.boxes.front();
  const float extent = host.get("height"), gap = host.get("gap");
  const float step = (host.get("width") + gap) / host.get("count");
  const bool separate = r.underlying == "separate";
  if (r.kind != "reftest" || !(extent > 0 && step > gap) || (!separate && r.underlying != "continuous"))
    throw std::runtime_error("invalid column context");
  PaintList list;
  std::size_t index = 1;
  float available = extent;
  int column = 0;
  for (int n = 0; n < (separate ? 2 : 1); ++n) {
    const auto& b = r.boxes.at(index++);
    GridElement root(checked(parse_grid_template(b.tracks, r.context)), {.base=style_for(b)});
    const auto count = static_cast<std::size_t>(b.get("child_count"));
    baseline_leaves(root, r, index, count);
    index += count;
    const auto state = root.layout_grid({});
    const float top = b.get("border_top"), bottom = b.get("border_bottom");
    const float margin = b.get("top_margin");
    const auto parts = checked(state.fragments(extent, available - top - margin, GridFragmentainer::column));
    for (std::size_t j = 0; j < parts.size(); ++j) {
      const auto& part = parts[j];
      if (j) { ++column; available = extent; }
      if (!part.clip.size.height) continue;
      const float y = extent - available + (j ? 0 : margin);
      const float h = part.clip.size.height + (j ? 0 : top) + (part.remaining ? 0 : bottom);
      if (column >= host.get("count") || y+h > extent) throw std::runtime_error("column overflow");
      const float x = step*column + b.get("left_margin");
      root.place_layout({{x, y - (j ? part.clip.origin.y : 0)}, state.box.size});
      list.push_clip({{x, y}, {state.box.size.width, h}});
      root.paint(list);
      list.pop_clip();
      available = extent - y - h;
    }
  }
  if (index != r.boxes.size() || !column) throw std::runtime_error("missing fragmented grid");
  return paint_commands(list, {});
}
} // namespace grid_wpt

#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_frame.hpp"
#include "cgpui/ui/grid_fieldset.hpp"
#include "cgpui/ui/grid_lanes.hpp"

namespace grid_wpt {

inline std::string fieldset_crash(const Request& r) {
  using namespace cgpui;
  if (r.kind != "crash" || r.boxes.size() != 1)
    throw std::runtime_error("expected one empty fieldset");
  const auto& b = r.boxes.front();
  GridFieldsetElement field(checked(parse_grid_template(r.css, r.context)), style_for(b));
  auto& content = field.content();
  const auto& t = content.grid_template();
  LayoutInput input;
  input.constraints.max_size.width = b.values.at("available_width");
  if (b.get("first_line_rule")) {
    // The universal empty rule matches the fieldset, but the anonymous
    // Grid has no first formatted line of its own, even when empty.
    const GridTextScope path[]{{}, {.grid_container=true}};
    (void)checked(grid_text_first_height(measure_text(" ").line_metrics.line_height, path));
    if (t.inline_sizing != GridSizing::fit_content) throw std::runtime_error("expected inline fieldset");
  } else {
    if (!t.lanes || t.lanes->display != GridLaneDisplay::block)
      throw std::runtime_error("missing grid-lanes fieldset");
    const auto& style = content.style();
    const float room = input.constraints.max_size.width - style.margin.left - style.margin.right
        - style.padding.left - style.padding.right;
    const auto lanes = checked(layout_grid_lanes(t, {}, {.available=room}));
    if (!lanes.areas.empty() || lanes.stacking_size != 0)
      throw std::runtime_error("empty fieldset generated a lane item");
  }
  const auto size = field.layout(input).size;
  if (!field.content_bounds() || !std::isfinite(size.width + size.height) ||
      size.width <= 0 || size.height <= 0 || !content.children().empty())
    throw std::runtime_error("empty fieldset lost its anonymous box");
  (void)content.block_baseline();
  PaintList paint;
  field.paint(paint);
  return {};
}

// HTML uses a styled button Grid directly. Fieldsets have a distinct
// anonymous content box. Preserve all intrinsic button labels.
inline std::string fieldset_panel(const Request& r) {
  using namespace cgpui;
  const bool columns = r.boxes.at(0).get("button_columns") != 0;
  if (r.kind != "reftest" || r.property != "grid-panel" || r.boxes.size() < 3 ||
      r.boxes[1].get("child_count") != r.boxes.size() - 2 ||
      ((columns || r.boxes.size() != 3) && !r.boxes[0].get("button_host")))
    throw std::runtime_error("invalid control subgrid");
  const auto& b = r.boxes.front();
  const auto& host = r.boxes[1];
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b)});
  auto tracks = checked(parse_grid_template(host.tracks, r.context));
  Images images;
  std::size_t index = 2;
  std::vector<AnyElement> children;
  while (index < r.boxes.size()) children.push_back(build_item(r, index, images));
  AnyElement control;
  if (b.get("fieldset_host"))
    control = std::make_unique<GridFieldsetElement>(std::move(tracks), style_for(host), std::move(children));
  else if (b.get("button_host"))
    control = std::make_unique<GridElement>(std::move(tracks), StyleState{.base=style_for(host)}, std::move(children));
  else throw std::runtime_error("unknown control");
  configure(*control, host, checked(parse_grid_placement(host.css, r.context)));
  root.children().push_back(std::move(control));
  const auto result = root.layout_grid({});
  if (result.subgrids.size() != 1 ||
      !(columns ? result.subgrids.front().columns : result.subgrids.front().rows).subgrid)
    throw std::runtime_error("control lost shared parent tracks");
  return framed_paint(r, root, images);
}

} // namespace grid_wpt

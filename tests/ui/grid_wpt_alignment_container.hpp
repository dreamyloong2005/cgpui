#pragma once

#include "grid_wpt_alignment_flex.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// The same inline and table formatting contexts consume the exported
// baselines of two independent boxes: a Grid and the author's flex match.
inline std::string alignment_container(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const auto first = static_cast<std::size_t>(b.get("siblings"))+1;
  const bool table = b.get("row_height") != 0;
  const bool flex = b.get("flex_reference") != 0;
  if (r.kind != "reftest" || first < (table ? 4U : 3U) || first > 4 ||
      first > r.boxes.size() || r.boxes.size() > first+3)
    throw std::runtime_error("invalid baseline container line");
  std::unique_ptr<StyledElement> box;
  if (flex) box = std::make_unique<StyledElement>(style_for(b));
  else box = std::make_unique<GridElement>(checked(parse_grid_template(r.css, r.context)),
                                           StyleState{.base=style_for(b)});
  BaselineScroller* scroll = nullptr;
  for (std::size_t i = first; i < r.boxes.size(); ++i) {
    const auto& item = r.boxes[i];
    AnyElement child;
    if (item.get("bar_width")) {
      auto scroller = std::make_unique<BaselineScroller>(item);
      scroll = scroller.get();
      child = std::move(scroller);
    } else child = std::make_unique<LaneLine>(item);
    configure(*child, item, flex ? GridPlacement{} : checked(parse_grid_placement(item.css, r.context)));
    box->children().push_back(std::move(child));
  }
  const auto layout = [&](float width) {
    if (flex) return flex_container_baseline(*box, r, first, width);
    auto& root = dynamic_cast<GridElement&>(*box);
    LayoutInput input;
    if (width > 0) input.constraints.min_size.width = input.constraints.max_size.width = width;
    const auto size = root.layout(input).size;
    const auto exported = root.block_baseline(b.get("last_line") != 0);
    if (!exported && !root.children().empty()) throw std::runtime_error("missing Grid container baseline");
    return exported.value_or(size.height+b.get("outer_bottom"));
  };
  if (scroll) {
    const auto width = b.get("initial_width");
    (void)layout(width);
    if (!(width > 0 && box->layout_bounds()->size.width == width))
      throw std::runtime_error("initial width not applied");
    scroll->scroll_top(b.get("scroll_top"));
  }
  const float mt = b.get("outer_top");
  const float base = mt + layout(0);
  const auto size = box->layout_bounds()->size;
  float ascent = base;
  float descent = mt + size.height + b.get("outer_bottom")-base;
  const float gap = table ? b.get("spacing") : measure_text(" ").logical_size.width;
  const float pad = b.get("cell_padding");
  const float top = b.get("table_top") + pad + (table ? gap : 0);
  std::vector<std::unique_ptr<LaneLine>> labels;
  std::vector<float> baselines;
  float h = b.get("row_height") - 2*pad;
  for (std::size_t i = 1; i < first; ++i) {
    const auto& item = r.boxes[i];
    auto label = std::make_unique<LaneLine>(item);
    const auto natural = label->layout({}).size;
    const auto baseline = label->grid_baseline(natural, {}, false, false);
    if (!baseline) throw std::runtime_error("missing inline label");
    if (item.get("cell_top") || item.get("cell_bottom")) h = std::max(h, natural.height);
    else {
      ascent = std::max(ascent, *baseline);
      descent = std::max(descent, natural.height-*baseline);
    }
    baselines.push_back(*baseline);
    labels.push_back(std::move(label));
  }
  h = std::max(h, ascent+descent);
  float x = table ? gap+pad : 0;
  const auto atom = [&] {
    box->place_layout({{x, top+ascent-base+mt}, size});
    x += size.width;
  };
  for (std::size_t i = 0; i < labels.size(); ++i) {
    const auto& item = r.boxes[i+1];
    const auto used = labels[i]->layout_bounds()->size;
    const auto y = item.get("cell_bottom") ? h-used.height : item.get("cell_top") ? 0 : ascent-baselines[i];
    labels[i]->place_layout({{x, top+y}, used});
    x += used.width + gap + 2*pad;
    if (!table && i == 0) { atom(); x += gap; }
  }
  PaintList list;
  float height = h;
  if (table) {
    atom();
    x += pad+gap;
    height = top+h+pad+gap;
    list.fill_rect({{0, b.get("table_top")}, {x, height-b.get("table_top")}}, box_color(b, "table_"));
  } else x -= gap;
  if (x > b.get("available_width")) throw std::runtime_error("container baseline line wraps");
  for (const auto& label : labels) label->paint(list);
  box->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << x << ' ' << height << " : " << paint_commands(list, {});
  return out.str();
}

} // namespace grid_wpt

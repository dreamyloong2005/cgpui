#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_scrollport.hpp"
#include "cgpui/ui/element_scroll_nodes.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

inline std::string scroll_result(cgpui::Size frame, cgpui::Rect client, cgpui::Size scroll,
                                 bool x, bool y, float baseline, cgpui::Point offset,
                                 const cgpui::PaintList& list, const Images& images) {
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != cgpui::PaintCommandKind::text) continue;
    const auto [p, size] = cmd.text.bounds;
    if (p.x < client.origin.x || p.y < client.origin.y ||
        p.x + size.width > client.origin.x + client.size.width ||
        p.y + size.height > client.origin.y + client.size.height)
      throw std::runtime_error("scrollport would clip text");
  }
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << frame.width << ' ' << frame.height << ' ' << client.origin.x << ' ' << client.origin.y
      << ' ' << client.size.width << ' ' << client.size.height << ' ' << scroll.width << ' '
      << scroll.height << ' ' << x << ' ' << y << ' ' << baseline << ' ' << offset.x << ' ' << offset.y
      << " : " << paint_commands(list, images);
  return out.str();
}

inline std::string grid_scroll_paint(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.empty()) throw std::runtime_error("expected a scrolling reftest");
  const auto& b = r.boxes.front();
  Images images;
  PaintList list;
  const Size bars{b.get("bar_width"), b.get("bar_height")};
  // A single float with mandatory scrollbars and an unwrapped, definite
  // block. Its native normal-flow child supplies the reference geometry.
  if (r.property == "grid-scroll-block") {
    if (r.boxes.size() != 2 || !r.boxes[1].get("paint_label") || !source.empty())
      throw std::runtime_error("invalid scrolling block");
    std::size_t i = 1;
    auto child = build_item(r, i, images);
    const auto extent = style_for(r.boxes[1]).preferred_size;
    const auto size = child->layout({.constraints = {extent, extent}}).size;
    child->paint(list);
    const Size frame{size.width + bars.width, size.height + bars.height};
    return scroll_result(frame, {{}, size}, size, true, true, 0, {}, list, images);
  }
  auto grid = std::make_unique<GridElement>(checked(parse_grid_template(source, r.context)),
                                           StyleState{.base = style_for(b)});
  for (std::size_t i = 1; i < r.boxes.size();) grid->children().push_back(build_item(r, i, images));
  if (r.property == "grid-scroll-offset") {
    ScrollState state;
    ScrollElement port(state, std::move(grid));
    const Size extent{b.values.at("clip_width"), b.values.at("clip_height")};
    LayoutInput input{.constraints = {extent, extent}};
    (void)port.layout(input);
    state.set_offset({b.values.at("scroll_left"), b.values.at("scroll_top")});
    const auto size = port.layout(input).size;
    port.paint(list);
    return scroll_result(size, {{}, state.viewport_size()}, state.content_size(), false, false,
                         0, state.offset(), list, images);
  }
  if (r.property != "grid-scroll-port") throw std::runtime_error("unknown scroll program");
  const auto policy = [](float code) {
    if (code == 0) return GridOverflow::automatic;
    if (code == 1) return GridOverflow::scroll;
    if (code == 2) return GridOverflow::hidden;
    throw std::runtime_error("invalid overflow policy");
  };
  const GridScrollbarOptions options{policy(b.values.at("overflow_x")), policy(b.values.at("overflow_y")),
                                     bars, {b.get("scroll_left"), b.get("scroll_top")}};
  const auto port = checked(layout_grid_scrollport(*grid, options));
  if ((port.offset.x || port.offset.y) && b.values.contains("fill_r"))
    throw std::runtime_error("scrolling a stationary background requires a separate layer");
  grid->offset_layout({port.client.origin.x - port.offset.x, port.client.origin.y - port.offset.y});
  // The sole text probe has an independently sized fixed block and no
  // overflow. Other probes require native clipping, including partial fills.
  const bool label = r.boxes.size() == 2 && r.boxes[1].get("paint_label");
  if (!label) list.push_clip(port.client);
  grid->paint(list);
  if (!label) list.pop_clip();
  const float baseline = b.get("inline_probe") ? grid->block_baseline().value_or(port.client.size.height) : 0;
  return scroll_result(port.frame, port.client, port.layout.scroll_size, port.horizontal, port.vertical,
                       baseline, port.offset, list, images);
}

} // namespace grid_wpt

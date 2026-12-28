#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt {

inline std::string visual_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  const auto input = parent_constraints(in);
  int count;
  auto host = read_box(in, 0, 0, count);
  if (count < 1 || count > 16 || !host.text.values.empty()) throw std::runtime_error("invalid visual host");
  std::vector<Box> items;
  for (int i = 0; i < count; ++i) {
    int nested;
    items.push_back(read_box(in, i + 1, 1, nested));
    if (nested || items.back().flex) throw std::runtime_error("expected atomic visual item");
  }
  const auto background = [&](Style& style) {
    int color;
    if (!(in >> color) || color < -1 || color > 0xffffff) throw std::runtime_error("invalid visual color");
    if (color >= 0) style.background_color = rgb(color >> 16, (color >> 8) & 255, color & 255);
  };
  background(host.style);
  bool black;
  if (!(in >> black)) throw std::runtime_error("invalid visual border");
  if (black) host.style.border_color = rgb(0, 0, 0);
  FlexElement root(host.css);
  root.set_box_style(host.style);
  apply_box(root, host);
  std::vector<Element*> nodes{&root};
  std::vector<visual_detail::Run> runs;
  for (auto& box : items) {
    background(box.style);
    bool center, link;
    if (!(in >> center >> link)) throw std::runtime_error("invalid visual label style");
    AnyElement node;
    if (box.text.values.empty()) {
      if (center || link) throw std::runtime_error("missing visual label");
      node = std::make_unique<StyledElement>(box.style);
    } else {
      auto measured = measured_text(box.text);
      if (measured.values.contains("word_1")) throw std::runtime_error("expected one unbroken word");
      auto label = std::make_unique<grid_wpt::AhemBox>(measured, box.style);
      runs.push_back({label.get(), grid_wpt::PaintLabel(measured), center, link});
      node = std::move(label);
    }
    apply_box(*node, box);
    nodes.push_back(node.get());
    root.append_child(std::move(node));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra visual fields");
  (void)root.layout(input);
  PaintList list;
  root.paint(list);
  // These panels have no overlapping items, clipping or z stacking.
  for (const auto& run : runs) run.draw(list);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt

#pragma once

#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// Keep the unpainted baseline marker, inline host, and all hidden children
// in the measured tree. Only the WPT container and visible runs carry ink.
inline std::string baselines_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.size() < 3 || nodes.size() > 16 || !dynamic_cast<InlineLine*>(tree.get()))
    throw std::runtime_error("invalid inline baseline tree");
  in.seekg(start);
  std::vector<Box> boxes;
  int count;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, count));
  auto& host = dynamic_cast<FlexElement&>(*nodes[2]);
  auto style = host.box_style();
  style.background_color = color(in);
  style.border_color = color(in);
  host.set_box_style(style.with_foreground_color(rgb(0, 0, 0)));
  for (std::size_t i = 3; i < nodes.size(); ++i) {
    bool visible;
    if (!(in >> visible)) throw std::runtime_error("missing label visibility");
    if (dynamic_cast<LabelElement*>(nodes[i])) {
      if (!visible) throw std::runtime_error("hidden anonymous run");
      continue;
    }
    auto run = measured_text(boxes[i].text);
    if (run.get("text_em")) run.values["paint_label"] = 1;
    else run.values["glyph_r"] = 0;
    run.values["visibility_hidden"] = !visible;
    dynamic_cast<grid_wpt::AhemBox&>(*nodes[i]).replace_text(std::move(run));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra inline baseline fields");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << '|';
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail

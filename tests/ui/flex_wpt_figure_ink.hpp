#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_figure_labels.hpp"
#include "flex_wpt_paint_box.hpp"

namespace flex_wpt::panel_detail {

inline void figure_commands(std::ostream& out, const cgpui::PaintList& list,
                            const std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  std::vector<const ImageElement*> images;
  for (const auto* node : nodes)
    if (const auto* image = dynamic_cast<const ImageElement*>(node)) images.push_back(image);
  out << std::setprecision(9) << dump_bounds(nodes) << "| " << list.commands().size();
  std::size_t index = 0;
  const auto rect = [&](Rect r) {
    out << ' ' << r.origin.x << ' ' << r.origin.y << ' ' << r.size.width << ' ' << r.size.height;
  };
  for (const auto& cmd : list.commands()) {
    if (cmd.clip_rect || cmd.clip_stack.truncated || cmd.metadata != PaintMetadata{})
      throw std::runtime_error("unexpected figure clipping or composition");
    if (cmd.kind == PaintCommandKind::image) {
      const auto& draw = cmd.image;
      if (index >= images.size() || draw.tint || draw.source_rect || !draw.asset.id.value ||
          draw.asset.id != images[index]->asset().id ||
          draw.asset.logical_size.width != images[index]->asset().logical_size.width ||
          draw.asset.logical_size.height != images[index]->asset().logical_size.height)
        throw std::runtime_error("invalid figure image");
      ++index;
      rect(draw.bounds);
      out << " I " << draw.asset.id.value << ' ' << draw.asset.logical_size.width
          << ' ' << draw.asset.logical_size.height;
    } else if (!write_stroke(out, cmd)) {
      if (cmd.kind != PaintCommandKind::solid_rect) throw std::runtime_error("unexpected figure ink");
      rect(cmd.solid_rect.rect);
      out << " R " << box_rgb(cmd.solid_rect.color);
    }
  }
  if (index != images.size()) throw std::runtime_error("missing figure images");
}

inline std::string figure_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  (void)tree->layout(input);
  PaintList list;
  bool labels;
  if (!(in >> labels)) throw std::runtime_error("invalid figure type");
  if (labels) {
    int width, height, fill;
    if (!(in >> width >> height >> fill) || width <= 0 || height <= 0 || fill < 0 || fill > 0xffffff)
      throw std::runtime_error("invalid figure underlay");
    list.fill_rect({{}, {static_cast<float>(width), static_cast<float>(height)}},
                   rgb(fill >> 16, (fill >> 8) & 255, fill & 255));
  }
  tree->paint(list);
  std::ostringstream out;
  figure_commands(out, list, nodes);
  if (labels) FigureDigits{}.stream(out, nodes, in);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra figure fields");
  return out.str();
}

} // namespace flex_wpt::panel_detail

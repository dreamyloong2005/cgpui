#pragma once

#include "flex_wpt_self_ink.hpp"
#include "flex_wpt_overflow_radial.hpp"

namespace flex_wpt::panel_detail {

inline std::string overflow_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.size() < 2 || nodes.size() > 3 || !dynamic_cast<FlexElement*>(tree.get()))
    throw std::runtime_error("invalid overflow tree");
  in.seekg(start);
  std::vector<Box> boxes;
  int count;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, count));
  std::string mode;
  in >> mode;
  const auto size = tree->layout(input).size;
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << "0 " << dump_bounds(nodes) << '|' << size.width << ' ' << size.height
      << ' ' << list.commands().size();
  const auto rect = [&](Rect r) {
    out << ' ' << r.origin.x << ' ' << r.origin.y << ' ' << r.size.width << ' ' << r.size.height;
  };
  for (const auto& cmd : list.commands()) {
    if (!write_stroke(out, cmd)) {
      rect(cmd.solid_rect.rect);
      out << ' ' << box_rgb(cmd.solid_rect.color);
    }
    out << ' ' << cmd.clip_rect.has_value();
    if (cmd.clip_rect) rect(*cmd.clip_rect);
  }
  out << '|';
  if (mode == "radial" && list.commands().size() == 1) {
    overflow_radial(out, list.commands().front(), in);
  } else if (mode == "labels" && list.commands().size() == nodes.size()) {
    GlyphCache cache;
    out << "labels " << nodes.size() - 1;
    for (std::size_t i = 1; i < nodes.size(); ++i) {
      const auto& fill = list.commands()[i];
      const auto box = nodes[i]->layout_bounds().value();
      const auto painted = fill.solid_rect.rect;
      if (fill.kind != PaintCommandKind::solid_rect || !fill.clip_rect ||
          painted.origin.x != box.origin.x || painted.origin.y != box.origin.y ||
          painted.size.width != box.size.width || painted.size.height != box.size.height)
        throw std::runtime_error("invalid clipped run");
      PaintList labels;
      self_label(labels, boxes[i], box);
      if (labels.commands().size() != 1) throw std::runtime_error("invalid overflow label");
      const auto& cmd = labels.commands().front();
      const bool sideways = cmd.metadata == grid_wpt::sideways_text;
      if (cmd.kind != PaintCommandKind::text || (!sideways && cmd.metadata != PaintMetadata{}))
        throw std::runtime_error("unsupported overflow lettering");
      out << ' ';
      grid_wpt::paint_glyphs(out, cmd.text, cache, sideways, fill.clip_rect);
    }
  } else throw std::runtime_error("invalid overflow capture");
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra overflow fields");
  return out.str();
}

} // namespace flex_wpt::panel_detail

#pragma once

#include "flex_wpt_paint.hpp"
#include "flex_wpt_list.hpp"
#include "flex_wpt_stack_boxes.hpp"
#include "flex_wpt_stack_ink.hpp"

namespace flex_wpt {

// Retain the boxes while replacing a non-Flex formatting context. The
// initial MathML glyph layout isn't part of the final screenshot.
inline cgpui::AnyElement change_display(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  int count;
  const auto host = read_box(in, 0, 0, count);
  if (count < 2 || !host.flex) throw std::runtime_error("missing display transition");
  StyledElement original(Style{});
  std::vector<Element*> nodes;
  for (int i = 0; i < count; ++i)
    original.children().push_back(read_node(in, nodes, 1));
  for (auto* node : nodes) paint_style(*node, in);
  (void)original.layout(input);
  PaintList initial;
  original.paint(initial);
  auto row = std::make_unique<FlexElement>(host.css);
  row->set_box_style(host.style);
  for (auto& item : original.children()) row->append_child(std::move(item));
  return row;
}

inline std::string stack_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  std::string mode;
  in >> mode;
  const auto input = parent_constraints(in);
  AnyElement tree;
  if (mode == "display") {
    tree = change_display(in, input);
  } else if (mode == "list") {
    tree = list_subject(in, input);
  } else if (mode == "siblings") {
    tree = StackBox::read(in).build(in);
  } else if (mode == "labels" || mode == "clip") {
    std::vector<Element*> nodes;
    tree = read_node(in, nodes, 0);
    for (auto* node : nodes) paint_style(*node, in);
  } else throw std::runtime_error("unknown stack query");
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra stack input");
  const auto size = tree->layout(input).size;
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << size.width << ' ' << size.height << ' ' << list.commands().size();
  for (const auto& cmd : list.commands()) {
    if (mode == "clip" && (cmd.kind != PaintCommandKind::text || !cmd.clip_rect))
      throw std::runtime_error("missing text or clip rectangle");
    if (cmd.kind == PaintCommandKind::image && !cmd.image.asset.id.value && !cmd.clip_rect) {
      auto r = cmd.image.bounds;
      out << " @ " << r.origin.x << ' ' << r.origin.y << ' ' << r.size.width << ' ' << r.size.height << " 0";
      continue;
    }
    const bool text = cmd.kind == PaintCommandKind::text;
    const bool bordered = mode == "list" && cmd.kind == PaintCommandKind::rounded_rect;
    if ((cmd.clip_rect && mode != "clip") || (!text && !bordered && cmd.kind != PaintCommandKind::solid_rect))
      throw std::runtime_error("unsupported stack command");
    const auto r = text ? cmd.text.bounds : cmd.solid_rect.rect;
    const auto c = text ? cmd.text.color : cmd.solid_rect.color;
    const auto byte = [](float v) {
      if (!(v >= 0 && v <= 1)) throw std::runtime_error("bad stack color");
      return static_cast<int>(std::lround(v * 255));
    };
    if (c.a != 1 || (text && (cmd.text.lines.size() != 1 || cmd.text.glyphs.empty() ||
        cmd.text.content.find_first_of(" \n\t") != std::string::npos)))
      throw std::runtime_error("stack paint requires one opaque, unbroken line");
    const auto tag = text ? cmd.text.content : bordered ? list_border(cmd.rounded_rect) : "-";
    out << ' ' << tag << ' ' << r.origin.x << ' ' << r.origin.y
        << ' ' << r.size.width << ' ' << r.size.height << ' '
        << ((byte(c.r) << 16) | (byte(c.g) << 8) | byte(c.b));
    if (mode == "clip") {
      const auto& line = cmd.text.lines.front();
      if (line.byte_start || line.byte_end != cmd.text.content.size() ||
          line.glyph_start || line.glyph_end != cmd.text.glyphs.size())
        throw std::runtime_error("truncated text paint");
      const auto& [p, s] = *cmd.clip_rect;
      out << ' ' << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' ' << cmd.text.font.weight;
    }
  }
  if (mode == "labels" || mode == "list" || mode == "clip") stack_ink(out, list, mode == "clip");
  return out.str();
}

} // namespace flex_wpt

#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_paint_box.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// These nested flex children contain one centred, unwrapped Latin digit.
// Use the live text leaf for both axes and inherit the painted item's clip.
inline void matrix_label(std::ostream& out, const Box& box, const cgpui::Element& node,
                         const cgpui::PaintCommand& stroke, cgpui::GlyphCache& cache) {
  using namespace cgpui;
  if (!stroke.clip_rect || stroke.clip_stack.truncated || !box.text.get("text_em"))
    throw std::runtime_error("missing clipped scroll label");
  const auto run = measured_text(box.text);
  const grid_wpt::PaintLabel label(run);
  if (label.text.size() != 1 || label.text[0] < '0' || label.text[0] > '9')
    throw std::runtime_error("invalid scroll digit");
  const auto size = label.measure(label.text).logical_size;
  const auto [p, s] = node.layout_bounds().value();
  const bool vertical = run.get("vertical") != 0;
  const float x = p.x + s.width / 2, y = p.y + s.height / 2;
  const Point origin{(vertical ? y : x) - size.width/2, (vertical ? -x : y) - size.height/2};
  PaintList list;
  if (vertical) list.push_metadata(grid_wpt::sideways_text);
  list.fill_text({origin, size}, rgb(0, 0, 0), label.text, label.font, label.em);
  if (vertical) list.pop_metadata();
  if (list.commands().size() != 1) throw std::runtime_error("missing scroll glyph");
  const auto& cmd = list.commands().front();
  if (cmd.kind != PaintCommandKind::text ||
      cmd.metadata != (vertical ? grid_wpt::sideways_text : PaintMetadata{}))
    throw std::runtime_error("invalid scroll glyph transform");
  // A partly visible item can have a completely hidden glyph. Preserve
  // pre-clip coverage and let the capture apply the enclosing stroke clip.
  out << ' ';
  grid_wpt::paint_glyphs(out, cmd.text, cache, vertical);
}

inline std::string scroll_matrix_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.size() < 3 || nodes.size() > 19 || !(nodes.size() % 2))
    throw std::runtime_error("invalid matrix tree");
  in.seekg(start);
  int count;
  std::vector<Box> boxes;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i ? 1 : 0, count));
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra matrix fields");
  const auto size = tree->layout(input).size;
  PaintList list;
  tree->paint(list);
  const auto commands = list.commands();
  if (commands.size() != nodes.size()/2 + 1) throw std::runtime_error("missing matrix borders");
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << '|' << size.width << ' ' << size.height
      << ' ' << commands.size();
  for (const auto& cmd : commands) {
    if (!write_stroke(out, cmd)) throw std::runtime_error("unsupported matrix brush");
    out << ' ' << cmd.clip_rect.has_value();
    if (cmd.clip_rect) {
      const auto [p, s] = *cmd.clip_rect;
      out << ' ' << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height;
    }
  }
  out << '|' << commands.size()-1;
  GlyphCache cache;
  for (std::size_t i = 1; i < commands.size(); ++i)
    matrix_label(out, boxes[i*2], *nodes[i*2], commands[i], cache);
  return out.str();
}

} // namespace flex_wpt::panel_detail

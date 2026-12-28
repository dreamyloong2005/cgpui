#pragma once

#include "flex_wpt_figure_ink.hpp"
#include "flex_wpt_visual_ink.hpp"
#include "flex_wpt_symbol_ink.hpp"

namespace flex_wpt::panel_detail {

// Preserve the anonymous text item's exported baseline. A separate unplaced
// run uses only CSS line-height and the native font's metrics; it supplies
// masks for the control, never its layout position.
inline void replaced_label(std::ostream& out, const grid_wpt::AhemBox& node, const Box& box) {
  using namespace cgpui;
  const auto run = measured_text(box.text);
  const grid_wpt::PaintLabel face(run);
  const auto text = face.measure(face.text);
  const auto frame = node.layout_bounds().value();
  if (frame.size.width < text.logical_size.width || !run.values.contains("word_1") ||
      run.values.contains("word_2") || box.css.rtl)
    throw std::runtime_error("unsupported anonymous label");
  const auto baseline = node.grid_baseline(frame.size, {}, false, false).value();
  const auto height = run.get("line_height");
  const auto draw = [&](Point p) {
    PaintList list;
    list.fill_text({p, text.logical_size}, rgb(0, 0, 0), face.text, face.font, face.em);
    out << "| ";
    visual_detail::stream(out, list);
  };
  out << "| " << face.em << ' ' << height << ' ' << baseline;
  draw({frame.origin.x, frame.origin.y + baseline - text.line_metrics.baseline});
  draw({0, (height - text.line_metrics.line_height)/2});
}

inline std::string replaced_panel(std::istream& in) {
  using namespace cgpui;
  if ((in >> std::ws).peek() == 's') {
    std::string mode;
    if (!(in >> mode) || mode != "svg") throw std::runtime_error("invalid replaced mode");
    return symbol_panel(in);
  }
  PaintList list;
  bool cover;
  if (!(in >> cover)) throw std::runtime_error("invalid replaced background");
  if (cover) {
    int width, height, fill;
    if (!(in >> width >> height >> fill) || width <= 0 || height <= 0 || fill < 0 || fill > 0xffffff)
      throw std::runtime_error("invalid overlapping backdrop");
    list.fill_rect({{}, {static_cast<float>(width), static_cast<float>(height)}},
                   rgb(fill >> 16, (fill >> 8) & 255, fill & 255));
  }
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (!(in >> std::ws).eof() || nodes.size() < 2 || nodes.size() > 3)
    throw std::runtime_error("invalid replaced nodes");
  (void)tree->layout(input);
  tree->paint(list);
  std::ostringstream out;
  figure_commands(out, list, nodes);
  if (const auto* label = dynamic_cast<const grid_wpt::AhemBox*>(nodes[1])) {
    in.clear();
    in.seekg(start);
    int count;
    (void)read_box(in, 0, 0, count);
    if (count != 2) throw std::runtime_error("unexpected text sibling");
    replaced_label(out, *label, read_box(in, 1, 1, count));
  }
  return out.str();
}

} // namespace flex_wpt::panel_detail

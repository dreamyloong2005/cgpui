#pragma once

#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// The native Flex host places border boxes. Reuse Grid's native word
// wrapper in the final CSS content area, without adding margins twice.
inline void self_label(cgpui::PaintList& list, const Box& b, cgpui::Rect bounds) {
  using namespace cgpui;
  const auto& s = b.style;
  const auto& p = s.padding;
  const auto& edge = s.border_width;
  Point origin{bounds.origin.x + p.left + edge.left, bounds.origin.y + p.top + edge.top};
  const float w = bounds.size.width - p.left - p.right - edge.left - edge.right;
  const float h = bounds.size.height - p.top - p.bottom - edge.top - edge.bottom;
  auto run = measured_text(b.text);
  if (b.text.get("text_shift")) {
    auto text = b.text;
    measure_label(text);
    const grid_wpt::PaintLabel face(text);
    const auto label = face.measure(face.text);
    const auto em = text.get("text_strut_em");
    const auto raise = text.get("text_shift") > 0 ? em / 3 : -em / 5;
    origin.y += run.get("baseline_y") - raise - label.line_metrics.baseline;
    list.fill_text({origin, label.logical_size}, rgb(0, 0, 0), face.text, face.font, face.em);
    return;
  }
  run.values["paint_label"] = 1;
  run.values["rtl_lines"] = b.css.rtl;
  grid_wpt::WordLayout words;
  words.wrap(run, run.get("vertical") ? h : w);
  words.place(run, w, h);
  grid_wpt::draw_label(list, run, words, {}, origin);
}

inline std::string self_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.empty() || nodes.size() > 64) throw std::runtime_error("invalid self alignment panel");
  // Recover the authored font descriptors from the very same tree, not a
  // second list of coordinates or labels supplied by the reference.
  in.seekg(start);
  std::vector<Box> boxes;
  int children;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i ? 1 : 0, children));
  for (auto* node : nodes) {
    const auto decorate = [&](Style s) {
      s.background_color = color(in);
      s.border_color = color(in);
      return s;
    };
    if (auto* flex = dynamic_cast<FlexElement*>(node)) flex->set_box_style(decorate(flex->box_style()));
    else {
      auto& block = dynamic_cast<StyledElement&>(*node);
      block.set_box_style(decorate(block.style()));
    }
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra self alignment fields");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  for (std::size_t i = 1; i < nodes.size(); ++i) {
    if (!boxes[i].text.get("text_em")) continue;
    // A table's anonymous line box wraps at its cell, not its max-content probe.
    const auto* host = boxes[i-1].table.role == 2 ? nodes[i-1] : nodes[i];
    self_label(list, boxes[i], host->layout_bounds().value());
  }
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail

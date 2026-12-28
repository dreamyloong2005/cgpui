#pragma once

#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// U+0070 in the pinned Ahem font has advance 1000 and y=[-200,0].
// Its descent is at the left after a clockwise rotation and at the
// right after a counterclockwise one. Other admitted letters fill the em.
inline void writing_words(cgpui::PaintList& ink, const cgpui::Element& node, const Box& b,
                          const std::string& letters) {
  using namespace cgpui;
  using G = GridWritingMode;
  const auto placement = node.grid_placement();
  const auto mode = placement.writing_mode.value();
  const bool vertical = mode != G::horizontal_tb;
  const bool reverse = mode == G::sideways_lr;
  auto run = measured_text(b.text);
  const auto em = run.get("space_width");
  if (!(em > 0) || run.get("line_height") != em || vertical != bool(run.get("vertical")))
    throw std::runtime_error("invalid Ahem metrics");
  run.values["glyph_r"] = 0;
  run.values["vertical_rl"] = mode == G::vertical_rl || mode == G::sideways_rl;
  run.values["rtl_lines"] = placement.rtl.value() != reverse;
  const auto box = node.layout_bounds().value();
  const auto& edge = b.style.border_width;
  const float w = box.size.width - edge.left - edge.right;
  const float h = box.size.height - edge.top - edge.bottom;
  grid_wpt::WordLayout words;
  words.wrap(run, vertical ? h : w);
  words.place(run, w, h);
  if (words.runs.size() != letters.size() || words.lines != static_cast<int>(letters.size()))
    throw std::runtime_error("missing independent Ahem lines");
  for (std::size_t i = 0; i < letters.size(); ++i) {
    auto rect = words.runs[i];
    if (rect.size.width != em || rect.size.height != em)
      throw std::runtime_error("not one Ahem glyph per line");
    if (letters[i] == 'p') {
      if (vertical) {
        if (reverse) rect.origin.x += .8f * em;
        rect.size.width = .2f * em;
      } else {
        rect.origin.y += .8f * em;
        rect.size.height = .2f * em;
      }
    }
    rect.origin.x += box.origin.x + edge.left;
    rect.origin.y += box.origin.y + edge.top;
    ink.fill_rect(rect, rgb(0, 0, 0));
  }
}

inline std::string writing_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  int count, children;
  auto root = read_box(in, 0, 0, count);
  if (count < 1 || count > 32 || !root.text.values.empty()) throw std::runtime_error("invalid writing panel");
  std::vector<Box> items;
  std::vector<std::string> labels(count);
  for (int i = 0; i < count; ++i) {
    items.push_back(read_box(in, i + 1, 1, children));
    if (children || items.back().flex) throw std::runtime_error("nested writing item");
  }
  FlexElement tree(root.css);
  root.style.border_color = color(in);
  tree.set_box_style(root.style);
  apply_box(tree, root);
  std::vector<Element*> nodes{&tree};
  for (std::size_t i = 0; i < items.size(); ++i) {
    auto& b = items[i];
    b.style.background_color = color(in);
    b.style.border_color = color(in);
    if (!(in >> labels[i]) || labels[i].size() > 32 || labels[i].find_first_not_of("pbce") != std::string::npos)
      throw std::runtime_error("unsupported Ahem coverage");
    auto item = panel_item(b, "labels", count, {});
    apply_box(*item, b);
    nodes.push_back(item.get());
    tree.append_child(std::move(item));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra writing fields");
  (void)tree.layout(input);
  PaintList boxes, glyphs;
  tree.paint(boxes);
  for (std::size_t i = 0; i < items.size(); ++i) writing_words(glyphs, *nodes[i+1], items[i], labels[i]);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, boxes);
  out << "| ";
  visual_detail::stream(out, glyphs);
  return out.str();
}

} // namespace flex_wpt::panel_detail

#pragma once

#include "flex_wpt_paint.hpp"
#include "flex_wpt_panel_words.hpp"
#include "flex_wpt_row_ink.hpp"

namespace flex_wpt::panel_detail {

// One unbroken Ahem word with individually colored full-em spans.
inline void colored_cells(cgpui::PaintList& list, const cgpui::Element& node, const Box& item) {
  using namespace cgpui;
  const auto& text = item.text;
  const auto em = text.get("space_width");
  const auto r = node.layout_bounds().value();
  if (text.values.contains("word_1") || text.get("line_height") != em || em <= 0 ||
      text.get("word_0") != r.size.width || r.size.height != em)
    throw std::runtime_error("invalid full-width Ahem word");
  int n = 0;
  while (text.values.contains("text_cell_" + std::to_string(n))) {
    const auto c = text.get("text_cell_" + std::to_string(n));
    if (c < 0 || c > 0xffffff || c != std::floor(c)) throw std::runtime_error("invalid Ahem span");
    const int value = static_cast<int>(c);
    list.fill_rect({{r.origin.x + n * em, r.origin.y}, {em, em}},
                   rgb(value >> 16, (value >> 8) & 255, value & 255));
    ++n;
  }
  if (n * em != r.size.width) throw std::runtime_error("incomplete Ahem word");
}

inline std::string nested_strip(std::istringstream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  for (auto* node : nodes) paint_style(*node, in);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra nested panel fields");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  // Re-read the original word and font inputs, never a second layout. These
  // non-overlapping labels are not clipped by the item (including height:0).
  in.clear();
  in.seekg(start);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int children;
    const auto b = read_box(in, i, i != 0, children);
    if (b.text.get("text_em")) row_ink::draw(list, *nodes[i], b);
    if (b.text.values.contains("text_cell_0")) colored_cells(list, *nodes[i], b);
    // A flex item's placed border box already excludes margins. The Grid
    // AhemBox paint path would add them again, displacing the glyphs.
    if (b.style.foreground_color) words(list, *nodes[i], b, *b.style.foreground_color);
  }
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail

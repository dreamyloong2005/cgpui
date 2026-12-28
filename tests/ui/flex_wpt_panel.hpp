#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_panel_dispatch.hpp"
#include "flex_wpt_formatted_row.hpp"
#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_pair_ink.hpp"
#include "flex_wpt_panel_words.hpp"
#include "flex_wpt_self_ink.hpp"
#include "flex_wpt_row_ink.hpp"
#include "flex_wpt_strip_nested.hpp"
#include "flex_wpt_table_ink.hpp"
#include "flex_wpt_tile_ink.hpp"
#include "flex_wpt_visual_ink.hpp"
#include "flex_wpt_writing_ink.hpp"
#include <cctype>

namespace flex_wpt::panel_detail {

inline std::string query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  std::string mode;
  if (std::isalpha((in >> std::ws).peek())) {
    in >> mode;
    if (auto result = dispatch_flow(mode, in)) return std::move(*result);
    if (mode == "glyph") return row_ink::glyph(in);
    if (mode == "paired") return paired_panel(in);
    if (mode == "table") return table_panel(in);
    if (mode == "writing") return writing_panel(in);
    if (mode == "self") return self_panel(in);
    if (mode == "nested") return nested_strip(in);
    if (!(mode == "tiles" || mode == "labels" || mode == "strips" || mode == "gap" || mode == "formatted"))
      throw std::runtime_error("unknown panel mode");
  }
  const auto input = parent_constraints(in);
  int count;
  auto outer = read_box(in, 0, 0, count);
  if ((!count && mode != "tiles") || count > 32 || !outer.text.values.empty())
    throw std::runtime_error("invalid panel");
  std::vector<Box> items;
  for (int i = 0; i < count; ++i) {
    int nested;
    items.push_back(read_box(in, i + 1, 1, nested));
    if (nested || items.back().flex) throw std::runtime_error("non-atomic panel item");
  }
  FlexElement root(outer.css);
  outer.style.background_color = color(in);
  if (!mode.empty()) outer.style.border_color = color(in);
  root.set_box_style(outer.style);
  apply_box(root, outer);
  std::vector<Element*> nodes{&root};
  std::optional<Color> ink;
  std::vector<TileLabel> digits;
  std::vector<FormattedLabel> formatted;
  for (auto& b : items) {
    b.style.background_color = color(in);
    b.style.border_color = color(in);
    ink = color(in);
    if (mode == "tiles") digits.push_back(TileLabel::read(in, ink, b));
    if (mode == "formatted") formatted.push_back(FormattedLabel::read(in, ink, b));
    auto child = panel_item(b, mode, count, ink);
    apply_box(*child, b);
    nodes.push_back(child.get());
    root.append_child(std::move(child));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra panel fields");
  (void)root.layout(input);
  PaintList list;
  root.paint(list);
  if (mode == "labels")
    for (std::size_t i = 0; i < items.size(); ++i) row_ink::draw(list, *nodes[i+1], items[i]);
  for (std::size_t i = 0; i < digits.size(); ++i) digits[i].draw(list, *nodes[i+1], items[i]);
  for (std::size_t i = 0; i < formatted.size(); ++i) formatted[i].draw(list, *nodes[i+1], items[i]);
  if (mode.empty() && ink) words(list, *nodes.back(), items.back(), *ink);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail

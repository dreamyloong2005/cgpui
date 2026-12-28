#pragma once

#include "flex_wpt_manual_fragment.hpp"
#include "flex_wpt_manual_page_text.hpp"
#include "flex_wpt_manual_ink.hpp"

#include <limits>

namespace flex_wpt::manual_detail {

inline std::string page(std::istream& in) {
  using namespace cgpui;
  std::string mode, media;
  float width, height, em;
  if (!(in >> mode >> media >> width >> height >> em) || mode != "page" ||
      (media != "print" && media != "screen") ||
      !(width > 0 && width <= 1024 && height > 0 && height <= 1024 && em > 0 && em <= 32))
    throw std::runtime_error("bad manual sheet");
  PageFont font{grid_wpt::decode(in), em};
  const auto head = grid_wpt::decode(in);
  const auto tail = grid_wpt::decode(in);
  const auto input = parent_constraints(in);
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  auto& root = dynamic_cast<FlexElement&>(*tree);
  if (nodes.size() != root.children().size()+1) throw std::runtime_error("unexpected page subtree");
  std::vector<std::string> texts;
  for (auto* node : nodes) {
    int fill, border;
    if (!(in >> fill >> border)) throw std::runtime_error("missing page ink");
    auto place = node->grid_placement();
    const auto breaks = grid_wpt::decode(in);
    if (!breaks.empty()) place.breaks = css_detail::checked(parse_grid_placement(breaks)).breaks;
    node->set_grid_placement(place);
    texts.push_back(grid_wpt::decode(in));
    const auto paint = [&](Style style) {
      if (fill >= 0) style.background_color = ink(fill);
      if (border >= 0) style.border_color = ink(border);
      return style;
    };
    if (node == &root) root.set_box_style(paint(root.box_style()));
    else {
      auto& item = dynamic_cast<StyledElement&>(*node);
      item.set_box_style(paint(item.style()));
    }
  }
  if (!(in >> std::ws).eof() || !texts[0].empty()) throw std::runtime_error("extra page content");
  PaintList list;
  const float margin = head.empty() ? 0 : 8;
  const auto heading = font.draw(list, head, {margin, std::round(1.33f*em)}, width-2*margin, 1, true);
  const auto top = heading ? heading + 2*std::round(1.33f*em) : 0;
  (void)root.layout(input);
  root.offset_layout({margin, top});
  // Use the same viewport for percentage sizing in both media.
  const bool paged = media == "print";
  const auto breaks = paged ? css_detail::checked(root.fragment_breaks()) : FlexBreakPlan{};
  const bool before = breaks.before == FlexBreak::force, after = breaks.after == FlexBreak::force;
  const float extent = paged ? height : std::numeric_limits<float>::max();
  const float first = before && top > 0 ? 0 : extent-top;
  std::vector<FlexFragment> parts;
  if (paged) {
    auto flow = css_detail::checked(flex_fragment_flow(root, extent, first));
    if (flow.runs.size() != 1) throw std::runtime_error("expected a single painted page stream");
    parts = std::move(flow.runs.front().fragments);
    paint_bands(list, root, parts, {{margin, 0}, {width-margin, height}}, first);
  } else {
    parts = css_detail::checked(flex_fragments(root, extent, first));
    root.paint(list);
  }
  for (std::size_t i = 1; i < nodes.size(); ++i) {
    const auto r = nodes[i]->layout_bounds().value();
    const auto border = dynamic_cast<StyledElement&>(*nodes[i]).style().border_width.top;
    const auto used = font.draw(list, texts[i], {r.origin.x, r.origin.y+border}, r.size.width);
    if (used > std::ceil(r.size.height-border)) throw std::runtime_error("page text exceeds atomic item");
  }
  const auto& last = parts.back().clip;
  const auto end = last.origin.y + last.size.height;
  const float gap = tail.empty() ? 0 : std::round(1.34f*em);
  const float total = end + gap + font.draw(list, tail, {margin, end+gap}, width-2*margin, 2, true);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << "| " << top << ' ' << end << ' ' << total << ' '
      << before << ' ' << after << ' ' << parts.size();
  for (const auto& part : parts)
    out << ' ' << part.clip.origin.y << ' ' << part.clip.size.height << ' ' << part.forced_after;
  out << " | ";
  visual_detail::stream(out, list);
  return out.str();
}
} // namespace flex_wpt::manual_detail

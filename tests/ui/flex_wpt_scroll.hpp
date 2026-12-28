#pragma once

#include "flex_wpt_relayout.hpp"
#include "flex_wpt_scroll_overlay.hpp"
#include "cgpui/ui/flex_scroll.hpp"

namespace flex_wpt {

inline std::string scroll_query(std::string_view request) {
  while (request.starts_with(' ')) request.remove_prefix(1);
  const bool range = request.starts_with("range ");
  if (range) request.remove_prefix(6);
  const bool relayout = request.starts_with("relayout ");
  if (relayout) request.remove_prefix(9);
  std::istringstream in{std::string(request)};
  std::size_t index;
  if (!(in >> index)) throw std::runtime_error("invalid scroll target");
  const bool paint = (in >> std::ws).peek() == 'o';
  if (paint) {
    std::string mode;
    if (!(in >> mode) || mode != "overlay") throw std::runtime_error("invalid scroll capture");
  }
  const auto input = parent_constraints(in);
  std::vector<cgpui::Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  (void)tree->layout(input);
  const auto* host = nodes.at(index);
  if (relayout) {
    const auto next = parent_constraints(in);
    nodes.clear();
    update_node(in, *tree, nodes, 0);
    (void)tree->layout(next);
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra scroll fields");
  if (!nodes.at(index)) throw std::runtime_error("missing scroll target");
  if (paint && nodes.at(index) != host) throw std::runtime_error("changed scroll host");
  const auto m = cgpui::flex_scroll_metrics(*nodes.at(index));
  if (!m) throw std::runtime_error("not a native scroll container");
  const auto size = nodes[index]->layout_bounds().value().size;
  std::ostringstream out;
  out << std::setprecision(9) << m->client.width << ' ' << m->client.height << ' '
      << m->scroll.width << ' ' << m->scroll.height << ' ' << size.width << ' ' << size.height;
  if (range) out << ' ' << m->min_offset.x << ' ' << m->min_offset.y
                 << ' ' << m->max_offset.x << ' ' << m->max_offset.y;
  if (paint) scroll_detail::capture(out, *tree, *host);
  return out.str();
}

} // namespace flex_wpt

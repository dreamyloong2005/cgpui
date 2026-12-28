#pragma once

#include "flex_wpt_css.hpp"
#include "flex_wpt_runs_ink.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

namespace flex_wpt {

inline std::string runs_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  std::string action, spans, left, right;
  bool column;
  if (!(in >> column >> action >> spans >> left >> right) || !(in >> std::ws).eof() ||
      spans.empty() || spans.size() > 64 || spans.find_first_not_of("AHS") != std::string::npos)
    throw std::runtime_error("malformed text fixture");
  const auto first = css_detail::decode(left), last = css_detail::decode(right);
  FlexElement root(FlexStyle{.direction=column ? FlexFlow::column : FlexFlow::row});
  root.set_box_style(Style{}.with_preferred_size({784, 0}).with_font_size(16).with_foreground_color(rgb(0, 0, 0)));
  const auto populate = [&](bool reveal) {
    std::size_t at = 0;
    root.append_text(first);
    for (const char kind : spans) {
      if (kind == 'H' || (kind == 'S' && !reveal && action == "reveal")) continue;
      if (kind == 'S') at = root.children().size();
      Style style;
      if (kind == 'A' || reveal) style.position = Position::absolute;
      auto child = std::make_unique<StyledElement>(style);
      child->set_position(style.position);
      root.append_child(std::move(child));
    }
    root.append_text(last);
    return at;
  };
  const auto target = populate(false);
  (void)root.layout({});
  if (action == "hide" || action == "remove") {
    if (!target || !root.remove_child(target)) throw std::runtime_error("invalid span removal");
  } else if (action == "reveal") {
    // Showing an intervening span regenerates the surrounding anonymous boxes.
    while (!root.children().empty()) (void)root.remove_child(root.children().size() - 1);
    if (!populate(true)) throw std::runtime_error("invalid span reveal");
  } else if (action != "static") throw std::runtime_error("unknown text mutation");
  (void)root.layout({});
  std::ostringstream out;
  bool seen = false;
  for (const auto& item : root.children()) {
    if (item->position() == Position::absolute) continue;
    const auto& label = dynamic_cast<const LabelElement&>(*item);
    const auto box = label.layout_bounds().value();
    if (seen) out << ';';
    seen = true;
    constexpr std::string_view digits = "0123456789abcdef";
    for (unsigned char c : label.text()) out << digits[c/16] << digits[c%16];
    out << ' ' << box.origin.x << ' ' << box.origin.y << ' ' << box.size.width << ' ' << box.size.height;
  }
  if (!seen) throw std::runtime_error("no anonymous text");
  PaintList list;
  root.paint(list);
  out << '|';
  visual_detail::stream(out, list);
  run_probes(out, first, last);
  return out.str();
}

} // namespace flex_wpt

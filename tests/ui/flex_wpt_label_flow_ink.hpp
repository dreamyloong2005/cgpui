#pragma once

#include "flex_wpt_label_flow_text.hpp"
#include "flex_wpt_panel_item.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// The dynamic cases mutate flex-direction or append an atomic item.
// Keep the tree alive through the complete sequence; paint only the final state.
inline std::string label_flow_panel(std::istream& in) {
  using namespace cgpui;
  int steps;
  if (!(in >> steps) || steps < 0 || steps > 32)
    throw std::runtime_error("invalid label flow steps");
  FlexElement root(FlexStyle{});
  std::vector<Element*> nodes{&root};
  std::vector<Box> items;
  std::vector<std::pair<std::optional<Color>, bool>> labels;
  for (int step = 0; step <= steps; ++step) {
    const auto input = parent_constraints(in);
    int count;
    auto host = read_box(in, 0, 0, count);
    if (count < 1 || count > 32 || std::size_t(count) < root.children().size() || !host.text.values.empty())
      throw std::runtime_error("invalid label flow panel");
    items.clear();
    for (int i = 0; i < count; ++i) {
      int nested;
      items.push_back(read_box(in, i+1, 1, nested));
      if (nested || items.back().flex) throw std::runtime_error("nested label flow item");
    }
    if (step == steps) {
      host.style.background_color = color(in);
      host.style.border_color = color(in);
    }
    root.set_css_style(host.css);
    root.set_box_style(host.style);
    apply_box(root, host);
    for (std::size_t i = 0; i < items.size(); ++i) {
      auto& b = items[i];
      int z = 0;
      if (step == steps) {
        b.style.background_color = color(in);
        auto ink = color(in);
        bool center;
        if (!(in >> center >> z) || (z != 0 && z != -1) || ink.has_value() == b.text.values.empty() ||
            (center && !ink) || (z && (ink || b.style.position != Position::absolute)))
          throw std::runtime_error("invalid label flow decoration");
        b.style.z_index = z;
        labels.emplace_back(ink, center);
      }
      if (i == root.children().size()) {
        auto child = panel_item(b, "labels", count, {});
        nodes.push_back(child.get());
        root.append_child(std::move(child));
      } else {
        auto& child = dynamic_cast<grid_wpt::AhemBox&>(*nodes[i+1]);
        child.set_box_style(b.style);
        child.replace_text(measured_text(b.text));
      }
      apply_box(*nodes[i+1], b);
      nodes[i+1]->set_z_index(z);
    }
    (void)root.layout(input);
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra label fields");
  PaintList list;
  root.paint(list);
  for (std::size_t i = 0; i < items.size(); ++i)
    if (const auto [ink, center] = labels[i]; ink)
      flow_words(list, *nodes[i+1], items[i], *ink, center);
  std::ostringstream out;
  out << std::setprecision(9) << steps << ' ' << dump_bounds(nodes) << "| ";
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail

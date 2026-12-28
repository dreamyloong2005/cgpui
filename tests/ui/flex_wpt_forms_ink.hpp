#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_form_idle.hpp"
#include "flex_wpt_form_legend.hpp"
#include "flex_wpt_form_roles.hpp"
#include "flex_wpt_paint_box.hpp"
#include "flex_wpt_self_ink.hpp"

namespace flex_wpt::panel_detail {

inline void form_indicator(std::ostream& out, const cgpui::PaintList& list, const cgpui::ToggleControlElement& item) {
  using namespace cgpui;
  const auto commands = list.commands();
  if (item.checked() || commands.size() != 1 || commands[0].kind != PaintCommandKind::rounded_rect ||
      commands[0].clip_rect || commands[0].clip_stack.truncated || commands[0].metadata != PaintMetadata{})
    throw std::runtime_error("invalid painted toggle");
  const auto& op = commands[0].rounded_rect;
  const auto& radius = op.radius;
  const auto [p, s] = op.rect;
  if (!op.fill_enabled || !op.border_color || radius.top_left != radius.top_right ||
      radius.top_left != radius.bottom_left || radius.top_left != radius.bottom_right)
    throw std::runtime_error("invalid indicator brush");
  out << (item.kind() == ToggleControlKind::radio ? "radio " : "checkbox ")
      << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' ' << radius.top_left << ' '
      << op.border_width << ' ' << box_rgb(*op.border_color) << ' ' << box_rgb(op.color);
}

inline float form_root(std::istringstream& in, std::ostream& out, cgpui::PaintList& list,
                       float top, FormRoles& roles) {
  using namespace cgpui;
  auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.empty() || nodes.size() > 8) throw std::runtime_error("invalid control panel");
  const auto* toggle = dynamic_cast<const ToggleControlElement*>(nodes.back());
  if (toggle && nodes.size() == 1) {
    // A standalone block control uses its own authored fixed dimensions.
    const auto size = toggle->style_state().base.preferred_size;
    if (std::min(size.width, size.height) <= 0) throw std::runtime_error("not a fixed block control");
    input.constraints.min_size = input.constraints.max_size = size;
  }
  const auto size = tree->layout(input).size;
  out << dump_bounds(nodes) << "| ";
  if (top) tree->place_layout({{0, top}, size});
  tree->paint(list);
  in.clear();
  in.seekg(start);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int count;
    const auto b = read_box(in, i, i != 0, count);
    roles.observe(*nodes[i], b);
    if (b.form.data.get("group_em")) form_legend(list, *nodes[i], b);
    if (b.text.get("text_em") && !b.text.get("text_anonymous"))
      self_label(list, b, nodes[i]->layout_bounds().value());
  }
  if (toggle) form_indicator(out, list, *toggle);
  roles.indicator = toggle != nullptr;
  return top + size.height;
}

inline std::string forms_panel(std::istringstream& in) {
  int count;
  if (!(in >> count) || count < 1 || count > 12) throw std::runtime_error("invalid form host count");
  cgpui::PaintList list;
  std::ostringstream out;
  out << std::setprecision(9);
  FormRoles roles;
  float top = 0;
  for (int i = 0; i < count; ++i) {
    top = form_root(in, out, list, top, roles);
    if (roles.indicator && count != 1) throw std::runtime_error("mixed form indicators");
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra control fields");
  if (!roles.indicator) {
    out << roles.names.str() << ';';
    idle_form_ink(out, list, roles.editors, roles.buttons);
  }
  return out.str();
}

} // namespace flex_wpt::panel_detail

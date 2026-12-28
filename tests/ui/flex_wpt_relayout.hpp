#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt {

// Apply the next snapshot to the live subtree; appends preserve existing objects.
inline void update_node(std::istream& in, cgpui::Element& node,
                        std::vector<cgpui::Element*>& nodes, int depth, bool block_child = false,
                        cgpui::FlexElement* owner = nullptr) {
  using namespace cgpui;
  int count;
  const auto b = read_box(in, nodes.size(), depth, count);
  if (b.no_box) {
    if (!block_child || count || node.position() != Position::absolute) throw std::runtime_error("not a hidden leaf");
    nodes.push_back(nullptr); // CSSOM View: no associated CSS box.
    return;
  }
  auto* table = dynamic_cast<TableBox*>(&node);
  if (b.table.role != (table ? table->part_.role : 0)) throw std::runtime_error("changed table role");
  if (table) table->part_ = b.table;
  if (b.measure_baseline) throw std::runtime_error("baseline control during relayout");
  nodes.push_back(&node);
  const auto size = static_cast<std::size_t>(count);
  if ((!depth && !b.measure_text && !b.block_host && !b.grid.container) || b.flex) {
    auto& row = dynamic_cast<FlexElement&>(node);
    row.set_css_style(b.css);
    row.set_box_style(b.style);
    while (row.children().size() > size) (void)row.remove_child(row.children().size() - 1);
    for (const auto& child : row.children()) update_node(in, *child, nodes, depth + 1, false, &row);
    while (row.children().size() < size) row.append_child(read_node(in, nodes, depth + 1));
  } else if (b.form.data.get("editor_em")) {
    auto& editor = dynamic_cast<Editor&>(node);
    editor.model()->set_selection(0, editor.text().size());
    editor.model()->insert_text(ascii_run(b.form.data, "editor_char_"));
  } else if (b.text.get("text_anonymous")) {
    update_run(owner, node, b.text);
  } else if (!b.text.values.empty()) {
    auto& text = dynamic_cast<grid_wpt::AhemBox&>(node);
    text.set_box_style(b.style);
    text.replace_text(measured_text(b.text));
  } else if (b.image.width > 0 && b.image.height > 0) {
    if (count) throw std::runtime_error("image has children");
    auto& image = dynamic_cast<ImageElement&>(node);
    auto asset = image.asset();
    if (asset.logical_size.width != b.image.width || asset.logical_size.height != b.image.height) {
      asset.id = {2};
      asset.logical_size = b.image;
      image.set_source(image_source(asset));
    }
  } else {
    auto& block = dynamic_cast<StyledElement&>(node);
    if (dynamic_cast<grid_wpt::AhemBox*>(&block)) throw std::runtime_error("changed leaf kind");
    auto* grid = dynamic_cast<GridElement*>(&block);
    if (static_cast<bool>(grid) != b.grid.tracks.has_value()) throw std::runtime_error("changed grid kind");
    if (grid) grid->set_grid_template(*b.grid.tracks);
    block.set_box_style(b.style);
    auto& children = block.children();
    const bool append = size == children.size() + 1 && (grid || (b.table.role == 2 && children.empty()));
    if (!append && size != children.size()) throw std::runtime_error("changed block subtree");
    for (auto it = children.begin(); it != children.end();) {
      const auto index = nodes.size();
      update_node(in, **it, nodes, depth + 1, !grid);
      if (!nodes[index]) it = children.erase(it);
      else ++it;
    }
    if (append) children.push_back(read_node(in, nodes, depth + 1));
  }
  apply_box(node, b);
}

inline std::string relayout_query(std::string_view request) {
  std::istringstream in{std::string(request)};
  const auto initial = parent_constraints(in);
  std::vector<cgpui::Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  (void)tree->layout(initial);
  int steps = 0;
  do {
    if (++steps > 32) throw std::runtime_error("too many mutation steps");
    const auto changed = parent_constraints(in);
    nodes.clear();
    update_node(in, *tree, nodes, 0);
    (void)tree->layout(changed);
  } while (!(in >> std::ws).eof());
  return dump_bounds(nodes);
}

} // namespace flex_wpt

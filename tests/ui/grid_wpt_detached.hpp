#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/grid_tree_style.hpp"

namespace grid_wpt {

// The WPT styles an ordinary div, not a display:grid container. Capture
// its live declaration before removing the parent's children.
inline std::string detached_value(const Request& r) {
  using namespace cgpui;
  ElementTree tree;
  const auto parent = tree.set_root(std::make_unique<StyledElement>(Style{}));
  const auto child = tree.append_child(parent, std::make_unique<StyledElement>(Style{}));
  const auto attached = set_grid_style(tree, child, {r.css, r.context});
  if (!attached) throw std::runtime_error(attached.error().message);
  const GridComputedStyle live(tree, child);
  const auto before = checked(live.value(r.property));
  if (before.empty() || before != checked(grid_css_value(r.css, r.property, r.context, true)))
    throw std::runtime_error("missing pre-removal Grid style");
  (void)tree.reconcile_children(parent, {});
  if (tree.get(child) || !tree.get(parent) || !tree.children(parent).empty())
    throw std::runtime_error("could not detach styled element");
  return checked(live.value(r.property));
}

} // namespace grid_wpt

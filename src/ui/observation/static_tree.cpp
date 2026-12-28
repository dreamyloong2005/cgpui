#include "collector_internal.hpp"

#include "cgpui/ui/static_element_tree.hpp"

namespace cgpui::detail {

bool NodeCollector::static_node(const StaticElementTreeView& tree, ElementId id,
                                Parent parent, std::size_t depth) {
  const auto* node = tree.get(id);
  if (!node) return false;
  const auto index = frame_.nodes.size();
  auto role = AccessibilityRole::generic;
  if (node->kind == StaticElementKind::text) role = AccessibilityRole::text;
  if (node->kind == StaticElementKind::image) role = AccessibilityRole::image;
  if (!append(NodeSample{.parent = parent, .element_id = id, .source = NodeSource::static_node,
          .role = role, .name = std::string(node->text), .text = std::string(node->text),
          .bounds = node->bounds, .z_order = node->z_order, .enabled = node->enabled,
          .focusable = node->focusable}, depth)) return false;
  for (const auto child : tree.children(id)) {
    if (!static_node(tree, child, index, depth + 1)) return false;
  }
  return true;
}

} // namespace cgpui::detail

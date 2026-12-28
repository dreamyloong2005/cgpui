#include "collector_internal.hpp"
#include "flex_trace_internal.hpp"
#include "grid_trace_internal.hpp"

#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/widget_tree.hpp"

namespace cgpui::detail {

bool NodeCollector::dynamic_node(const Element& element, const ElementTree* tree,
                                  Parent parent, std::size_t depth) {
  const auto index = frame_.nodes.size();
  const bool owned = !tree && parent.has_value();
  auto source = owned ? NodeSource::owned_child : NodeSource::element;
  if (!owned && dynamic_cast<const WidgetNodeElement*>(&element)) source = NodeSource::widget;
  const auto id = !owned && element.id().value ? std::optional{element.id()} : std::nullopt;
  if (!append(NodeSample{.parent = parent, .element_id = id, .source = source,
          .key = element.key() ? element.key()->value : std::string{},
          .role = element.accessibility_role(), .name = element.accessibility_name(),
          .text = element.accessibility_text(), .value = element.accessibility_value(),
          .bounds = element.layout_bounds(), .z_order = element.z_order(),
          .enabled = element.enabled(), .focusable = element.focusable()}, depth)) return false;
  if (grids_) grids_->bind(element, frame_, index);
  if (flexes_) flexes_->bind(element, frame_, index);
  if (source != NodeSource::widget && !owned_children(element, index, depth + 1)) return false;
  if (tree) {
    for (auto child : tree->children(element.id())) {
      const auto* value = tree->get(child);
      if (value && !dynamic_node(*value, tree, index, depth + 1)) return false;
    }
  }
  return true;
}

} // namespace cgpui::detail

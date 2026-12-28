#include "collector_internal.hpp"
#include "grid_trace_internal.hpp"

#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/static_element_tree.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::detail {

NodeCollector::NodeCollector(FrameSample& frame, ObservationLimits limits, const FrameTags& tags,
                             GridTrace* grids, FlexTrace* flexes)
    : frame_(frame), limits_(limits), tags_(tags), grids_(grids), flexes_(flexes) {}

bool NodeCollector::collect(const ObservationSource& source) {
  if (const auto* tree = source.static_tree) {
    frame_.nodes.reserve(std::min(tree->size(), limits_.max_nodes));
    return static_node(*tree, tree->root_id(), {}, 1);
  }
  // A lower bound for the current tree without a separate counting traversal.
  if (source.tree) {
    const auto first_level = source.tree->children(source.tree->root_id()).size();
    frame_.nodes.reserve(std::min(1 + first_level, limits_.max_nodes));
  }
  const Element* root = source.tree ? source.tree->get(source.tree->root_id()) : source.root;
  if (root && !dynamic_node(*root, source.tree, {}, 1)) return false;
  if (grids_) grids_->finish(frame_, limits_.max_string_bytes);
  return true;
}

bool NodeCollector::append(NodeSample node, std::size_t depth) {
  if (depth > limits_.max_depth || frame_.nodes.size() >= limits_.max_nodes) return false;
  if (node.element_id && node.key.empty() && !tags_.empty()) {
    const auto tag = tags_.find(node.element_id->value);
    if (tag != tags_.end()) node.key = tag->second;
  }
  for (const auto* field : {&node.key, &node.name, &node.text, &node.value}) {
    if (field->size() > limits_.max_string_bytes) return false;
    limits_.max_string_bytes -= field->size();
  }
  if (node.parent) node.enabled = node.enabled && frame_.nodes[*node.parent].enabled;
  if (node.element_id) {
    const auto& input = frame_.input;
    node.focused = input.keyboard_focus_element_owner == node.element_id;
    node.hovered = input.hovered_element_id == node.element_id;
    node.captured = input.pointer_capture_owner == PointerCaptureOwner::element(*node.element_id);
  }
  frame_.nodes.push_back(std::move(node));
  return true;
}

} // namespace cgpui::detail

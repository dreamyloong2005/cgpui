#include "win32_uia_tree_state_internal.hpp"

#include <utility>

namespace cgpui {
namespace {
using Nodes = std::vector<Win32UiaProviderNode>;
using Callback = std::function<void(AccessibilityActionRequested)>;

void add_child(const Win32UiaProviderNode& node, auto& children) {
  if (node.parent_element_id) children[*node.parent_element_id].push_back(node.element_id);
}

void build_indexes(const Nodes& nodes, auto& indices, auto& children) {
  indices.reserve(nodes.size());
  // Grow child vectors before the entire replacement ID table is live.
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    indices.emplace(nodes[i].element_id, i);
    add_child(nodes[i], children);
  }
}
} // namespace

Win32UiaProviderTree::Win32UiaProviderTree(
    HWND initial_hwnd, std::uint64_t initial_root_element_id, Nodes initial_nodes, Callback initial_callback)
    : hwnd(initial_hwnd), root_element_id(initial_root_element_id),
      nodes(std::move(initial_nodes)), action_callback(std::move(initial_callback)) {
  build_indexes(nodes, node_indices, children);
}

void replace_win32_uia_provider_tree_state(
    const Win32UiaProviderTreeHandle& tree, HWND hwnd, std::uint64_t root_element_id,
    Nodes nodes, Callback action_callback) {
  if (!tree) return;
  const std::lock_guard lock(tree->mutex);
  bool same_ids = nodes.size() == tree->nodes.size(), same_topology = true;
  for (std::size_t i = 0; same_ids && i < nodes.size(); ++i) {
    same_ids = nodes[i].element_id == tree->nodes[i].element_id;
    if (nodes[i].parent_element_id != tree->nodes[i].parent_element_id) same_topology = false;
  }
  if (!same_ids) {
    decltype(tree->node_indices) indices;
    decltype(tree->children) children;
    build_indexes(nodes, indices, children);
    tree->node_indices.swap(indices);
    tree->children.swap(children);
  } else if (!same_topology) {
    decltype(tree->children) children;
    for (const auto& node : nodes) add_child(node, children);
    tree->children.swap(children);
  }
  tree->hwnd = hwnd;
  tree->root_element_id = root_element_id;
  tree->nodes.swap(nodes);
  tree->action_callback.swap(action_callback);
}

void invalidate_win32_uia_provider_tree(const Win32UiaProviderTreeHandle& tree) {
  if (!tree) return;
  const std::lock_guard lock(tree->mutex);
  tree->hwnd = nullptr;
  tree->root_element_id = 0;
  tree->nodes.clear();
  tree->node_indices.clear();
  tree->children.clear();
  tree->providers.clear();
  tree->action_callback = {};
}

} // namespace cgpui

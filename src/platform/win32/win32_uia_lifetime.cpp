#include "win32_uia_lifetime_internal.hpp"

#include <unordered_map>
#include <utility>

namespace cgpui {

Win32UiaProviderLifetimeDiagnostics reconcile_win32_uia_provider_lifetime(
    Win32UiaProviderTreeHandle& tree,
    HWND hwnd,
    std::uint64_t root_element_id,
    const std::vector<Win32UiaProviderNode>& previous_nodes,
    const std::vector<Win32UiaProviderNode>& current_nodes,
    std::function<void(AccessibilityActionRequested)> action_callback,
    std::vector<IRawElementProviderSimple*>& providers) {
  Win32UiaProviderLifetimeDiagnostics diagnostics;
  if (!tree) {
    tree = create_win32_uia_provider_tree(hwnd, root_element_id, current_nodes, action_callback);
  } else {
    replace_win32_uia_provider_tree_state(
        tree, hwnd, root_element_id, current_nodes, action_callback);
  }

  // Equal, strictly increasing IDs prove one-to-one reuse without a hash table.
  bool same_order = previous_nodes.size() == current_nodes.size() &&
                    providers.size() == current_nodes.size();
  for (std::size_t i = 0; same_order && i < current_nodes.size(); ++i) {
    const auto id = current_nodes[i].element_id;
    same_order = previous_nodes[i].element_id == id && (i == 0 || current_nodes[i - 1].element_id < id);
  }
  if (same_order) {
    for (std::size_t i = 0; i < providers.size(); ++i) {
      const auto& node = current_nodes[i];
      replace_win32_uia_provider_node(providers[i], node, node.element_id == root_element_id);
      diagnostics.reused_count += providers[i] != nullptr ? 1U : 0U;
    }
    diagnostics.active_count = diagnostics.reused_count;
    return diagnostics;
  }
  std::unordered_map<std::uint64_t, IRawElementProviderSimple*> retained;
  // Only the first slot for an ID is reusable. The others still own a reference.
  std::vector<IRawElementProviderSimple*> extra;
  for (std::size_t i = 0; i < providers.size(); ++i) {
    if (i >= previous_nodes.size() || !retained.emplace(previous_nodes[i].element_id, providers[i]).second)
      extra.push_back(providers[i]);
  }
  std::vector<IRawElementProviderSimple*> next;
  next.reserve(current_nodes.size());
  // An unpaired old slot may occupy an ID that will be created again.
  for (auto* provider : extra) retire_win32_uia_provider(provider);
  for (const Win32UiaProviderNode& node : current_nodes) {
    const auto existing = retained.find(node.element_id);
    if (existing == retained.end()) {
      auto* provider = create_win32_uia_provider(tree, node, node.element_id == root_element_id);
      next.push_back(provider);
      diagnostics.created_count += provider != nullptr ? 1U : 0U;
      continue;
    }
    replace_win32_uia_provider_node(existing->second, node, node.element_id == root_element_id);
    next.push_back(existing->second);
    diagnostics.reused_count += existing->second != nullptr ? 1U : 0U;
    retained.erase(existing);
  }

  const auto release = [&](IRawElementProviderSimple* provider) {
    if (!provider) return;
    provider->Release();
    ++diagnostics.retired_count;
  };
  for (auto* provider : extra) release(provider);
  for (const auto& entry : retained) retire_win32_uia_provider(entry.second);
  for (const auto& entry : retained) release(entry.second);
  diagnostics.active_count = diagnostics.created_count + diagnostics.reused_count;
  providers = std::move(next);
  return diagnostics;
}

void retire_win32_uia_provider_lifetime(
    Win32UiaProviderTreeHandle& tree,
    std::vector<IRawElementProviderSimple*>& providers) {
  for (IRawElementProviderSimple* provider : providers) {
    retire_win32_uia_provider(provider);
    if (provider != nullptr) provider->Release();
  }
  providers.clear();
  invalidate_win32_uia_provider_tree(tree);
  tree.reset();
}

} // namespace cgpui

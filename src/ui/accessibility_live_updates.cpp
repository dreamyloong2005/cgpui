#include "ui_accessibility_internal.hpp"

#include <algorithm>
#include <unordered_map>

namespace cgpui {
namespace {
using Node = PlatformAccessibilityNodeUpdate;

void append_changes(PlatformAccessibilityTreeUpdate& update, const Node& before, const Node& node) {
  const auto append = [&](PlatformAccessibilityLiveUpdateKind kind) {
    update.live_updates.push_back({
        .kind = kind,
        .element_id = node.element_id,
        .value = node.value,
        .text = node.text,
        .focused = node.focused,
    });
  };
  if (before.value != node.value) append(PlatformAccessibilityLiveUpdateKind::value_changed);
  if (before.text != node.text) append(PlatformAccessibilityLiveUpdateKind::text_changed);
  if (before.focused != node.focused) append(PlatformAccessibilityLiveUpdateKind::focus_changed);
}
} // namespace

void append_platform_accessibility_live_updates(
    PlatformAccessibilityTreeUpdate& update,
    const PlatformAccessibilityTreeUpdate& previous) {
  if (previous.nodes.empty() || update.nodes.empty()) return;
  // Static trees often arrive in ID order. Join them without a per-node
  // allocation, keeping the first old match even for duplicate IDs.
  if (std::ranges::is_sorted(previous.nodes, {}, &Node::element_id) &&
      std::ranges::is_sorted(update.nodes, {}, &Node::element_id)) {
    auto before = previous.nodes.begin();
    for (const auto& node : update.nodes) {
      while (before != previous.nodes.end() && before->element_id < node.element_id) ++before;
      if (before == previous.nodes.end()) break;
      if (before->element_id == node.element_id) append_changes(update, *before, node);
    }
    return;
  }

  // Never sort a view's nodes: live events follow the new traversal order.
  std::unordered_map<std::uint64_t, const Node*> by_id;
  by_id.reserve(previous.nodes.size());
  for (const auto& node : previous.nodes) by_id.emplace(node.element_id, &node);
  for (const auto& node : update.nodes) {
    const auto before = by_id.find(node.element_id);
    if (before != by_id.end()) append_changes(update, *before->second, node);
  }
}

} // namespace cgpui

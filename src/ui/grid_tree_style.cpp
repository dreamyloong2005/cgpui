#include "cgpui/ui/grid_tree_style.hpp"

#include "cgpui/ui/element_tree.hpp"

#include <algorithm>

namespace cgpui {
namespace grid_detail {

struct TreeRule {
  std::string declarations;
  GridCssContext context;
};

} // namespace grid_detail

namespace {

// Node state survives same-ID reconciliation. A handle must not extend
// this lifetime or depend on addresses inside ElementTree's node vector.
struct StyleSlot {
  std::shared_ptr<grid_detail::TreeRule> rule = std::make_shared<grid_detail::TreeRule>();
};

} // namespace

Result<void> set_grid_style(ElementTree& tree, ElementId id, GridCssRule rule) {
  const auto valid = grid_css_text(rule.declarations, rule.context);
  if (!valid) return std::unexpected(valid.error());
  auto* slot = tree.state_or_init<StyleSlot>(id);
  if (!slot)
    return std::unexpected(Error{ErrorCode::invalid_argument, "missing Grid style target"});
  *slot->rule = {std::string(rule.declarations), rule.context};
  return {};
}

GridComputedStyle::GridComputedStyle(ElementTree& tree, ElementId id) {
  // Reconciliation only matches nodes within a parent. A move to another
  // parent creates a new node and invalidates the old rule identity.
  while (auto* slot = tree.state_or_init<StyleSlot>(id)) {
    path_.push_back(slot->rule);
    const auto parent = tree.parent(id);
    if (!parent) break;
    id = *parent;
  }
  std::reverse(path_.begin(), path_.end());
}

Result<std::string> GridComputedStyle::value(std::string_view property) const {
  if (path_.empty()) return std::string{};
  std::vector<std::shared_ptr<const grid_detail::TreeRule>> owners;
  std::vector<GridCssRule> rules;
  owners.reserve(path_.size());
  rules.reserve(path_.size());
  for (const auto& link : path_) {
    const auto& node = owners.emplace_back(link.lock());
    if (!node) return std::string{};
    rules.push_back({node->declarations, node->context});
  }
  return grid_computed_value(rules, property);
}

} // namespace cgpui

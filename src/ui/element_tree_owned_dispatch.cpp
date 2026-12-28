#include "element_tree_owned_dispatch_internal.hpp"
#include "cgpui/ui/element_tree.hpp"
#include "element_flex_block_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {
namespace {

thread_local ElementId active_target;

bool owned_route(const ElementTree* tree, ElementId target) {
  if (!tree || !target.value) return false;
  if (const auto parent = tree->parent(target)) {
    const auto siblings = tree->children(*parent);
    if (std::ranges::find(siblings, target) == siblings.end()) return true;
  }
  // The background of an explicit block with registered children may
  // itself be the target. Do not activate every child on background clicks.
  const auto* block = plain_block(grid_detail::unwrap(tree->get(target)));
  if (!block) return false;
  for (const auto& child : block->children()) {
    if (child && child->id().value && tree->get(child->id()) == child.get()) return true;
  }
  return false;
}

} // namespace

OwnedRouteDispatch::OwnedRouteDispatch(const ElementTree* tree, ElementId target)
    : previous_(active_target) {
  active_target = owned_route(tree, target) ? target : ElementId{};
}

OwnedRouteDispatch::~OwnedRouteDispatch() { active_target = previous_; }

bool OwnedRouteDispatch::routed(const StyledElement& block, ElementId target) {
  return target.value && target == active_target && plain_block(&block);
}

} // namespace cgpui::flex_detail

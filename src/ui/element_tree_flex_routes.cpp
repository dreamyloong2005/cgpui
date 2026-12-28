#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_block_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {

struct Items {
  std::span<const AnyElement> children;
  bool flex = false;
  bool visible(const AnyElement& item) const {
    return item && !(flex && item->flex_item().collapsed);
  }
};

Items items(const Element& owner) {
  const auto* node = grid_detail::unwrap(&owner);
  if (const auto* row = dynamic_cast<const FlexElement*>(node); row && row->css_style())
    return {row->children(), true};
  if (const auto* block = flex_detail::plain_block(node)) return {block->children()};
  return {};
}

bool contains_flex(const Element& owner) {
  const auto list = items(owner);
  if (list.flex) return true;
  for (const auto& child : list.children)
    if (child && contains_flex(*child)) return true;
  return false;
}

} // namespace

// An owned item stays owned by its Flex box. It has no second mount,
// independent layout, paint or hit-test pass in ElementTree.
void ElementTree::refresh_flex_routes() const {
  FlexRoutes next;
  next.reserve(flex_routes_.size());
  std::unordered_map<std::uint64_t, std::unordered_map<std::string, ElementId>> keys;
  for (const auto& [id, route] : flex_routes_) {
    if (route.key) keys[route.parent.value].try_emplace(route.key->value, ElementId{id});
  }
  auto visit = [&](auto&& self, const Element& owner) -> void {
    const auto siblings = items(owner);
    for (std::size_t index = 0; index < siblings.children.size(); ++index) {
      const auto& item = siblings.children[index];
      if (!siblings.visible(item)) continue;
      auto id = item->id();
      const auto old = flex_routes_.find(id.value);
      if (old == flex_routes_.end() || old->second.parent != owner.id() || old->second.key != item->key()) {
        id = {};
        if (item->key()) {
          const auto& family = keys[owner.id().value];
          const auto found = family.find(item->key()->value);
          if (found != family.end()) id = found->second;
        }
      }
      if (!id.value || next.contains(id.value)) id = allocate_id();
      item->assign_id(id);
      next.emplace(id.value, FlexRoute{owner.id(), index, item->key()});
      self(self, *item);
    }
  };
  for (const auto& node : nodes_)
    if (contains_flex(*node.element)) visit(visit, *node.element);
  flex_routes_.swap(next);
}

void ElementTree::index_flex_owner(const Element& element) const {
  if (contains_flex(element)) refresh_flex_routes();
}

// Verify the complete path through the current owner, not a borrowed
// pointer: deleting or replacing an item invalidates its route immediately.
Element* ElementTree::flex_target(ElementId id) const {
  const auto it = flex_routes_.find(id.value);
  if (it == flex_routes_.end()) return nullptr;
  const auto& route = it->second;
  const auto* owner = get(route.parent);
  if (!owner) return nullptr;
  const auto list = items(*owner);
  const auto siblings = list.children;
  auto matches = [&](const AnyElement& e) { return list.visible(e) && e->id() == id; };
  if (route.index < siblings.size() && matches(siblings[route.index])) return siblings[route.index].get();
  // A preceding sibling may have been removed since layout.
  auto found = std::ranges::find_if(siblings, matches);
  return found == siblings.end() ? nullptr : found->get();
}

std::vector<ElementId> ElementTree::source_children(const Element& element) const {
  std::vector<ElementId> result;
  if (!flex_routes_.empty()) {
    const auto list = items(element);
    for (const auto& child : list.children) {
      if (!list.visible(child)) continue;
      const auto it = flex_routes_.find(child->id().value);
      if (it != flex_routes_.end() && it->second.parent == element.id()) result.push_back(child->id());
    }
  }
  if (!flex_routes_.contains(element.id().value)) {
    const auto explicit_children = children(element.id());
    result.insert(result.end(), explicit_children.begin(), explicit_children.end());
  }
  return result;
}

} // namespace cgpui

#include "cgpui/ui/keyed_widget_tree.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <limits>

namespace cgpui {

void KeyedWidgetTree::forget(std::string_view key) {
  if (installed_ && !key.empty() && std::ranges::find(forgotten_, key) == forgotten_.end())
    forgotten_.emplace_back(key);
}

bool KeyedWidgetTree::forgotten(const Element& element) const {
  const auto& key = element.key();
  return key && std::ranges::find(forgotten_, key->value) != forgotten_.end();
}

bool KeyedWidgetTree::install(const WindowRuntimeContext& cx, std::span<KeyedWidget> nodes) {
  if (runtime_ && (runtime_ != &cx.runtime || window_ != cx.window_runtime_id)) return false;
  const auto* record = cx.runtime.window_runtime_record(cx.window_runtime_id);
  if (!record || !record->active) return false;
  auto* previous = cx.runtime.mutable_element_tree(cx.window_runtime_id);
  if (previous != installed_) return false;

  // Validate the entire declaration before moving a single callback. Only
  // the previous active tree is searched; deleted ids can never come back.
  auto next = previous ? previous->next_id_ : std::uint64_t{2};
  // Keys can be views into any node's name/value, including short strings
  // whose storage changes when another node is moved.
  struct Match { ElementId id; ElementKey key; };
  std::vector<Match> matches(nodes.size() + 1);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const auto& entry = nodes[i];
    const auto prefix = nodes.first(i);
    if (entry.key.empty() || entry.parent > i ||
        std::ranges::find(prefix, entry.key, &KeyedWidget::key) != prefix.end()) return false;
    auto& match = matches[i + 1];
    match.key.value = entry.key;
    if (previous && std::ranges::find(forgotten_, entry.key) == forgotten_.end()) {
      for (const auto& old : previous->nodes_) {
        const auto& key = old.element->key();
        if (key && key->value == entry.key && old.element->accessibility_role() == entry.node.role) {
          match.id = old.id;
          break;
        }
      }
    }
    if (match.id.value) continue;
    if (next == std::numeric_limits<std::uint64_t>::max()) return false;
    match.id = ElementId{next++};
  }

  auto tree = std::make_unique<ElementTree>();
  tree->nodes_.reserve(matches.size());
  matches[0].id = tree->set_root(std::make_unique<WidgetNodeElement>(
      WidgetNode{.bounds = Rect{.size = cx.viewport_size}, .hit_testable = true}, Point{}));
  tree->next_id_ = next;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    auto& [id, key] = matches[i + 1];
    const auto parent = nodes[i].parent;
    const auto origin = parent ? nodes[parent - 1].node.bounds.origin : Point{};
    auto element = std::make_unique<WidgetNodeElement>(std::move(nodes[i].node), origin);
    element->set_key(std::move(key));
    tree->append_known_child(matches[parent].id, id, std::move(element));
    if (auto* out = nodes[i].id_out) *out = id;
  }
  (void)tree->layout_root(LayoutInput{.constraints = {.max_size = cx.viewport_size}});
  if (previous) {
    for (auto& node : tree->nodes_) {
      if (auto* old = previous->find_node(node.id)) node.states.swap(old->states);
    }
  }
  runtime_ = &cx.runtime;
  window_ = cx.window_runtime_id;
  installed_ = tree.get();
  forgotten_.clear();
  publish(cx, std::move(tree), previous);
  return true;
}

} // namespace cgpui

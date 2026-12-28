#include "element_layer_ordering.hpp"
#include "element_flex_layers_internal.hpp"
#include "element_grid_host_layers_internal.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>
#include <tuple>

namespace cgpui {
namespace {

// Grid items paint as inline blocks, except that positioned items and
// non-auto z-index participate in the positioned phase (CSS Grid §6.5).
// Order is only a tiebreaker within a painting phase. Out-of-flow children
// are not grid items and have no order-modified position of their own.
auto paint_key(const Element& element, bool grid, bool hosting) {
  const int z = element.z_order();
  const bool positioned = (grid || hosting) && z == 0 && grid_detail::positioned_layer(element);
  const int order = grid && element.position() == Position::relative ? element.grid_placement().order : 0;
  return std::tuple{z, positioned, order};
}

template <typename T>
std::vector<T*> ordered_children(
    std::span<const std::unique_ptr<Element>> children, const Element* owner, grid_detail::Traversal pass) {
  const bool grid = dynamic_cast<const GridElement*>(owner) != nullptr;
  const auto* flex = dynamic_cast<const FlexElement*>(owner);
  const bool css_flex = flex && flex->css_style();
  const auto* scope = grid_detail::HostLayers::active(pass);
  const auto* layers = flex_detail::Layers::active(pass);
  std::vector<T*> ordered;
  ordered.reserve(children.size());
  for (const auto& child : children) {
    if (!child || (scope && scope->promoted(owner, child.get()))) continue;
    if (layers && layers->promoted(owner, child.get())) continue;
    if (css_flex && child->flex_item().collapsed) continue;
    ordered.push_back(child.get());
    if (layers)
      for (auto* layer : layers->after(owner, child.get())) ordered.push_back(layer);
    if (scope)
      for (auto* layer : scope->after(owner, child.get())) ordered.push_back(layer);
  }
  const auto key = [&](const Element* e) {
    auto k = paint_key(*e, grid, scope && scope->owns(owner));
    if (css_flex) {
      const bool detached = e->position() != Position::relative;
      std::get<1>(k) = detached || e->grid_placement().stack_level_zero;
      std::get<2>(k) = layers ? layers->order(owner, e) : detached ? 0 : e->flex_item().order;
    }
    if (scope)
      if (const auto order = scope->order(owner, e)) std::get<2>(k) = *order;
    return k;
  };
  std::stable_sort(ordered.begin(), ordered.end(), [&](const Element* a, const Element* b) {
    return key(a) < key(b);
  });
  // Reversing after sorting reverses source-order ties as well.
  if (pass != grid_detail::Traversal::paint) std::reverse(ordered.begin(), ordered.end());
  return ordered;
}

} // namespace

std::vector<const Element*> paint_ordered_children(
    std::span<const std::unique_ptr<Element>> children, const Element* owner) {
  return ordered_children<const Element>(children, owner, grid_detail::Traversal::paint);
}

std::vector<const Element*> hit_test_ordered_children(
    const std::vector<std::unique_ptr<Element>>& children, const Element* owner) {
  return ordered_children<const Element>(children, owner, grid_detail::Traversal::hit);
}

std::vector<Element*> event_ordered_children(
    std::vector<std::unique_ptr<Element>>& children, const Element* owner) {
  return ordered_children<Element>(children, owner, grid_detail::Traversal::event);
}

} // namespace cgpui

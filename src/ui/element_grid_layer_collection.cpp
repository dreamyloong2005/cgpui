#include "element_grid_block_position_internal.hpp"
#include "element_grid_layer_index_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <algorithm>
#include <typeinfo>

namespace cgpui::grid_detail {
namespace {

bool isolates(const Element& item) {
  const auto& p = item.grid_placement();
  if (item.position() == Position::fixed || p.sticky || item.z_order() || p.z_index ||
      p.explicit_zero_z_index || (p.stack_level_zero && !p.relative_container)) return true;
  if (const auto* grid = dynamic_cast<const GridElement*>(&item);
      grid && grid->grid_template().containment.independent()) return true;
  const auto* box = dynamic_cast<const StyledElement*>(&item);
  return box && (box->style().opacity != 1 || box->style().transform != AffineTransform::identity());
}

int item_order(const Element& e) {
  return e.position() == Position::relative ? e.grid_placement().order : 0;
}

} // namespace

bool positioned_layer(const Element& item) {
  const auto& p = item.grid_placement();
  const auto& e = p.explicit_insets;
  return item.position() != Position::relative || p.relative_container || p.stack_level_zero ||
         e.left || e.top || e.right || e.bottom || isolates(item);
}

// Grid §6.5 and CSS 2 Appendix E: a relative item with auto z-index
// paints in the positioned phase but does not trap other positioned
// descendants. A nested Grid supplies order-modified tree order inside
// the outer item's position in that phase, not new sibling order values.
void HostLayers::collect(const Element& item, const StyledElement& box, LayerClips clips) {
  if (box.children().empty() || !box.layout_bounds() ||
      (pass_ == Traversal::event && !box.enabled())) return;
  const auto* grid = dynamic_cast<const GridElement*>(&box);
  const bool plain = typeid(box) == typeid(StyledElement);
  if (grid && !grid->grid_template().automatic_minimum) return;
  if (!grid && !plain && !dynamic_cast<const GridPositioningHost*>(&box)) return;
  const bool isolated = isolates(box);
  // Non-isolating blocks still clip their ordinary children at the padding
  // edge. Their positioned descendants are collected by the outer context.
  if (plain && (isolated || separates_clip(box))) {
    if (!layers_) layers_ = std::make_unique<Layers>();
    layers_->contexts.insert(&box);
  }
  if (isolated) return;
  const auto outer = clips.containing;
  clips.enter(box, grid || establishes_block_cb(box) || box.position() != Position::relative);
  const auto visit = [&](Element* child) {
    if (!child || (previous_ && previous_->promoted(&box, child))) return;
    const bool anchor = exports_anchor(box, *child);
    if (!plain && !grid && !anchor) return; // A custom host owns its other children.
    const auto path = clips.descend(*child, anchor, outer);
    if (positioned_layer(*child)) {
      if (!layers_) layers_ = std::make_unique<Layers>();
      const int order = dynamic_cast<const GridElement*>(owner_) ? item_order(item) : 0;
      layers_->by_host[&item].push_back(child);
      layers_->sources.emplace(child, Layers::Source{&box, order});
      if (path.flow) layers_->clips.emplace(child, *path.flow);
    }
    if (const auto* nested = dynamic_cast<const StyledElement*>(child)) collect(item, *nested, path);
  };
  if (!grid || box.children().size() < 2) {
    for (const auto& child : box.children()) visit(child.get());
    return;
  }
  std::vector<Element*> sorted;
  for (const auto& child : box.children()) if (child) sorted.push_back(child.get());
  std::stable_sort(sorted.begin(), sorted.end(), [](auto* a, auto* b) {
    return item_order(*a) < item_order(*b);
  });
  for (auto* child : sorted) visit(child);
}

} // namespace cgpui::grid_detail

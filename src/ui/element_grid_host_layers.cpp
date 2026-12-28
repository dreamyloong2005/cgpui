#include "element_grid_layer_index_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_block_position_internal.hpp"

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_positioning_host.hpp"

#include <typeinfo>

namespace cgpui::grid_detail {
namespace {

// Paint, hit tests and event callbacks have independent, reentrant stacks.
// A scope only covers the call into the real child, including widget paint.
thread_local const HostLayers* active_layers[3]{};

} // namespace

bool exports_anchor(const StyledElement& box, const Element& child) {
  const auto* host = dynamic_cast<const GridPositioningHost*>(&box);
  return host && child.position() == Position::absolute && host->grid_static_position(child).has_value();
}

const HostLayers* HostLayers::active(Traversal pass) {
  return active_layers[static_cast<int>(pass)];
}

// CSS Grid §6.5: a static item paints like an inline block. Its positioned
// descendants participate in the ancestor stacking context, at the item's
// order-modified position. A static ancestor outside the containing block
// chain does not clip them (CSS 2 §11.1.1).
HostLayers::HostLayers(const StyledElement& node, Traversal pass)
    : pass_(pass), previous_(active(pass)), owner_(&node) {
  const auto* grid = dynamic_cast<const GridElement*>(&node);
  if (grid ? !grid->grid_template().automatic_minimum : typeid(node) != typeid(StyledElement)) return;
  const bool context = grid || (previous_ && previous_->layers_->contexts.contains(&node));
  LayerClips clips;
  if (context && pass != Traversal::event && separates_clip(node)) {
    layers_ = std::make_unique<Layers>();
    layers_->separate_overflow = true;
    clips.enter(node, grid || establishes_block_cb(node) || node.position() != Position::relative ||
                        node.style().transform != AffineTransform::identity());
  }
  for (const auto& item : node.children()) {
    if (!item || (previous_ && previous_->promoted(&node, item.get()))) continue;
    const auto path = clips.descend(*item, clips.flow && exports_anchor(node, *item), {});
    if (path.flow) layers_->clips.emplace(item.get(), *path.flow);
    const auto* box = dynamic_cast<const StyledElement*>(item.get());
    if (box && (context || dynamic_cast<const GridElement*>(box))) collect(*box, *box, path);
  }
  if (layers_) active_layers[static_cast<int>(pass_)] = this;
}

HostLayers::HostLayers(std::span<const Detached> detached)
    : pass_(Traversal::paint), previous_(active(pass_)) {
  if (detached.empty()) return;
  layers_ = std::make_unique<Layers>();
  for (const auto& [parent, child] : detached) layers_->sources.emplace(child, Layers::Source{parent, 0});
  active_layers[static_cast<int>(pass_)] = this;
}

HostLayers::~HostLayers() {
  if (layers_) active_layers[static_cast<int>(pass_)] = previous_;
}

} // namespace cgpui::grid_detail

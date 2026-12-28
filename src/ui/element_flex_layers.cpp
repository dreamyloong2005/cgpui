#include "element_flex_layers_internal.hpp"
#include "element_flex_block_internal.hpp"

namespace cgpui::flex_detail {
namespace {

thread_local const Layers* scopes[3]{};

bool positioned(const Element& item) {
  const auto& p = item.grid_placement();
  return item.position() != Position::relative || item.z_order() || p.sticky ||
         p.stack_level_zero || p.relative_container;
}

} // namespace

bool Layers::isolates(const Element& item) {
  const auto& p = item.grid_placement();
  return item.position() == Position::fixed || item.z_order() || p.sticky ||
         p.explicit_zero_z_index || (p.stack_level_zero && !p.relative_container);
}

// CSS Flexbox §4.3: a static flex item paints like an inline block.
// Its positioned descendants share the surrounding stacking context
// unless an intervening box establishes an isolated or clipped subtree.
void Layers::collect(const Element& item, const Element& parent) {
  auto* box = plain_block(&parent);
  if (!box || isolates(parent) || box->style().overflow != Overflow::visible ||
      box->style().opacity != 1 || box->style().transform != AffineTransform::identity()) return;
  for (const auto& child : box->children()) {
    if (!child) continue;
    if (!positioned(*child)) {
      collect(item, *child);
      continue;
    }
    if (!index_) index_ = std::make_unique<Index>();
    index_->layers[&item].push_back(child.get());
    index_->sources.emplace(child.get(), std::pair{&parent, item.flex_item().order});
    // A relative box with auto z-index participates at zero but is
    // not a stacking context. Promote its positioned descendants too.
    if (!isolates(*child)) collect(item, *child);
  }
}

Layers::Layers(const FlexElement& owner, Pass pass) : owner_(owner), pass_(pass) {
  if (!owner.css_style()) return;
  for (const auto& item : owner.children()) {
    if (item && !item->flex_item().collapsed) collect(*item, *item);
  }
  activate();
}

void Layers::activate() {
  if (index_) {
    previous_ = active(pass_);
    scopes[static_cast<int>(pass_)] = this;
  }
}

Layers::~Layers() {
  if (index_) scopes[static_cast<int>(pass_)] = previous_;
}

const Layers* Layers::active(Pass pass) {
  return scopes[static_cast<int>(pass)];
}

bool Layers::promoted(const Element* parent, const Element* child) const {
  const auto it = index_->sources.find(child);
  if (it != index_->sources.end()) return it->second.first == parent;
  return previous_ && previous_->promoted(parent, child);
}

std::span<Element* const> Layers::after(const Element* owner, const Element* item) const {
  if (index_ && owner == &owner_) {
    const auto it = index_->layers.find(item);
    if (it != index_->layers.end()) return it->second;
  }
  return {};
}

int Layers::order(const Element* owner, const Element* child) const {
  if (owner == &owner_) {
    const auto it = index_->sources.find(child);
    if (it != index_->sources.end()) return it->second.second;
  }
  return child->position() == Position::relative ? child->flex_item().order : 0;
}

} // namespace cgpui::flex_detail

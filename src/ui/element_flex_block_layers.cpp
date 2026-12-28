#include "element_flex_layers_internal.hpp"
#include "element_flex_block_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

// A non-isolating flex container doesn't trap the stacking contexts of
// its flex items. Export the levels before the block sorts its siblings.
Layers::Layers(const StyledElement& owner, Pass pass) : owner_(owner), pass_(pass) {
  if (owner.children().size() < 2 || !plain_block(&owner)) return;
  for (const auto& node : owner.children()) {
    auto* row = dynamic_cast<const FlexElement*>(node.get());
    if (!row || !row->css_style() || row->position() != Position::relative || isolates(*row)) continue;
    const auto& s = row->box_style();
    if (s.overflow != Overflow::visible || s.opacity != 1 || s.transform != AffineTransform::identity())
      continue;
    for (const auto& child : row->children()) {
      if (!child || child->flex_item().collapsed ||
          (!child->z_order() && !child->grid_placement().stack_level_zero)) continue;
      if (!index_) index_ = std::make_unique<Index>();
      index_->layers[row].push_back(child.get());
      index_->sources.emplace(child.get(), std::pair{row, child->flex_item().order});
    }
    if (index_) {
      auto& list = index_->layers[row];
      std::stable_sort(list.begin(), list.end(), [](const Element* a, const Element* b) {
        const auto order = [](const Element* item) {
          return item->position() == Position::relative ? item->flex_item().order : 0;
        };
        return order(a) < order(b);
      });
    }
  }
  activate();
}

} // namespace cgpui::flex_detail

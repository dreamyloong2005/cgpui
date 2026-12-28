#include "element_flex_legacy_internal.hpp"

namespace cgpui::flex_detail {

// A child can move between modern and legacy parents. Translate the
// independent box properties on the measurement copy, never on the node.
// A zero box-flex is inflexible; a positive one participates in both
// growth and shrinkage. Only box-align establishes the cross alignment.
void use_legacy_item(FlexItem& item) {
  item.grow = item.shrink = item.box_flex;
  item.basis = {};
  item.order = item.box_ordinal_group;
  item.align_self = FlexAlign::automatic;
  item.safe_self = false;
}

} // namespace cgpui::flex_detail

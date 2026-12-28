#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::css_flex(FlexStyle style) && {
  grid_.reset();
  kind_ = Kind::row;
  flex_ = std::make_unique<FlexStyle>(style);
  return std::move(*this);
}

FlexItem& ElementBuilder::ensure_flex_item() {
  if (!flex_item_) {
    const auto& style = style_state_.base;
    flex_item_ = std::make_unique<FlexItem>();
    flex_item_->grow = style.flex_grow;
    if (style.flex_shrink_specified || style.flex_shrink != 0)
      flex_item_->shrink = style.flex_shrink;
  }
  return *flex_item_;
}

ElementBuilder ElementBuilder::flex_item(FlexItem item) && {
  ensure_flex_item() = item;
  return std::move(*this);
}

ElementBuilder ElementBuilder::flex_basis(FlexBasis basis) && {
  ensure_flex_item().basis = basis;
  return std::move(*this);
}

ElementBuilder ElementBuilder::flex_order(int order) && {
  ensure_flex_item().order = order;
  return std::move(*this);
}

ElementBuilder ElementBuilder::align_self(FlexAlign value) && {
  ensure_flex_item().align_self = value;
  return std::move(*this);
}

} // namespace cgpui

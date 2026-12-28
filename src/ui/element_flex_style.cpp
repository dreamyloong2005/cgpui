#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_style_internal.hpp"
#include "element_flex_words_internal.hpp"

namespace cgpui {

void apply_flex_factors(Element& element, const Style& style) {
  element.set_flex_grow(style.flex_grow);
  if (style.flex_shrink_specified || style.flex_shrink != 0)
    element.set_flex_shrink(style.flex_shrink);
}

FlexItem Element::flex_item() const {
  auto item = flex_item_ ? *flex_item_ : FlexItem{};
  item.grow = flex_grow_;
  if (shrink_specified_) item.shrink = flex_shrink_;
  return item;
}

void Element::set_flex_item(FlexItem item) {
  flex_item_ = std::make_shared<const FlexItem>(item);
  set_flex_grow(item.grow);
  set_flex_shrink(item.shrink);
}

void Element::copy_flex_item(const Element& source) {
  flex_item_ = source.flex_item_;
  flex_grow_ = source.flex_grow_;
  flex_shrink_ = source.flex_shrink_;
  shrink_specified_ = source.shrink_specified_;
}

FlexElement::FlexElement(FlexStyle style) : direction_(FlexDirection::row) {
  set_css_style(style);
}

const FlexStyle* FlexElement::css_style() const { return css_ ? &*css_ : nullptr; }

void FlexElement::set_css_style(FlexStyle style) {
  if (!css_) {
    for (const auto& child : children_)
      if (auto* run = dynamic_cast<flex_detail::AnonymousText*>(child.get())) run->css = true;
  }
  css_ = style;
  const bool row = style.direction == FlexFlow::row || style.direction == FlexFlow::row_reverse;
  direction_ = row ? FlexDirection::row : FlexDirection::column;
  gap_ = row ? style.column_gap : style.row_gap;
  const auto a = style.align_items;
  align_items_ = a == FlexAlign::center ? AlignItems::center :
      a == FlexAlign::stretch || a == FlexAlign::normal ? AlignItems::stretch :
      a == FlexAlign::end || a == FlexAlign::flex_end ? AlignItems::end : AlignItems::start;
  const auto j = style.justify_content;
  justify_content_ = j == FlexAlign::center ? JustifyContent::center :
      j == FlexAlign::space_between ? JustifyContent::space_between :
      j == FlexAlign::end || j == FlexAlign::flex_end ? JustifyContent::end : JustifyContent::start;
}

} // namespace cgpui

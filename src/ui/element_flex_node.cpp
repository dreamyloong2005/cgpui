#include "cgpui/ui/element_layout_nodes.hpp"

#include "element_layer_ordering.hpp"
#include "element_flex_layers_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_flex_words_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "text_style_inheritance.hpp"

#include <optional>
#include <utility>

namespace cgpui {

FlexElement::FlexElement(FlexDirection direction) : direction_(direction) {}

FlexDirection FlexElement::direction() const {
  return direction_;
}

float FlexElement::gap() const {
  return gap_;
}

void FlexElement::set_gap(float gap) {
  gap_ = gap;
  if (css_) {
    css_->row_gap = css_->column_gap = gap;
    css_->row_gap_percent = css_->column_gap_percent = 0;
    css_->row_gap_calculation = css_->column_gap_calculation = {};
  }
}

const Style& FlexElement::box_style() const {
  return box_style_;
}

void FlexElement::set_box_style(Style style) {
  grid_box_.reset();
  box_style_ = std::move(style);
}

AlignItems FlexElement::align_items() const {
  return align_items_;
}

void FlexElement::set_align_items(AlignItems align_items) {
  align_items_ = align_items;
  if (css_) css_->align_items = align_items == AlignItems::center ? FlexAlign::center :
      align_items == AlignItems::stretch ? FlexAlign::stretch :
      align_items == AlignItems::end ? FlexAlign::flex_end : FlexAlign::flex_start;
}

JustifyContent FlexElement::justify_content() const {
  return justify_content_;
}

void FlexElement::set_justify_content(JustifyContent justify_content) {
  justify_content_ = justify_content;
  if (css_) css_->justify_content = justify_content == JustifyContent::center ? FlexAlign::center :
      justify_content == JustifyContent::space_between ? FlexAlign::space_between :
      justify_content == JustifyContent::end ? FlexAlign::flex_end : FlexAlign::flex_start;
}

void FlexElement::append_child(std::unique_ptr<Element> child) {
  if (child) {
    if (auto* run = dynamic_cast<flex_detail::AnonymousText*>(child.get())) {
      run->css = css_.has_value();
      auto* tail = children_.empty() ? nullptr : dynamic_cast<flex_detail::AnonymousText*>(children_.back().get());
      if (css_ && tail && tail->whitespace == run->whitespace)
        return append_text(run->source, run->whitespace);
      if (css_ && !spaces_.empty() && spaces_.back().slot == children_.size() &&
          spaces_.back().mode == run->whitespace) {
        if (run->whitespace == GridWhiteSpace::pre) return append_text(run->source, run->whitespace);
        // A collapsed prefix only changes the source for later joins.
        run->source.insert(0, take_spaces(children_.size(), run->whitespace));
      }
    }
    children_.push_back(std::move(child));
  }
}

std::span<const std::unique_ptr<Element>> FlexElement::children() const {
  return children_;
}

void FlexElement::inherit_text_style(const Style& style) {
  inherited_text_style_ = inherited_text_style(style);
  // Nested intrinsic probes visit the children before this container's
  // own layout. They must see today's font even on the first measurement.
  if (!css_ || children_.empty()) return;
  const auto text = merge_inherited_text_style(inherited_text_style_, box_style_);
  for (const auto& child : children_) child->inherit_text_style(text);
}

ElementId FlexElement::hit_test(Point point) const {
  const auto bounds = grid_detail::FlexBox::border(*this);
  if (!bounds) return {};
  const bool inside = contains(*bounds, point);
  if (!css_ && !inside) return {};  // Legacy rows and columns are bounds-limited.
  const auto self = inside ? id() : ElementId{};
  // FlexElement::paint clips the descendants, not the container background.
  if (css_ && box_style_.overflow == Overflow::hidden &&
      !contains(flex_detail::BlockClip::descendants(box_style_, *bounds, flex_item().scrollbar_gutters), point))
    return self;

  const flex_detail::Layers scope(*this, grid_detail::Traversal::hit);
  for (const Element* child : hit_test_ordered_children(children_, this)) {
    const ElementId hit = child->hit_test(point);
    if (hit.value != 0) {
      return hit;
    }
  }
  return self;
}

} // namespace cgpui

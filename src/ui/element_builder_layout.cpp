#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::size(Size size) && {
  if (placement_ || size.width == 0 || size.height == 0) {
    auto& zeros = ensure_placement().zeros;
    zeros.width = size.width == 0;
    zeros.height = size.height == 0;
  }
  style_state_.base = style_state_.base.with_preferred_size(size);
  if (kind_ == Kind::fixed_size || kind_ == Kind::child_view) {
    size_ = size;
  }
  return std::move(*this);
}

ElementBuilder ElementBuilder::size(float width, float height) && {
  return std::move(*this).size(Size{.width = width, .height = height});
}

ElementBuilder ElementBuilder::w(float width) && {
  Size size = style_state_.base.preferred_size;
  if (kind_ == Kind::fixed_size || kind_ == Kind::child_view) {
    size = size_;
  }
  if (placement_ || width == 0) ensure_placement().zeros.width = width == 0;
  size.width = width;
  if (kind_ == Kind::fixed_size || kind_ == Kind::child_view) size_ = size;
  style_state_.base = style_state_.base.with_preferred_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::h(float height) && {
  Size size = style_state_.base.preferred_size;
  if (kind_ == Kind::fixed_size || kind_ == Kind::child_view) {
    size = size_;
  }
  if (placement_ || height == 0) ensure_placement().zeros.height = height == 0;
  size.height = height;
  if (kind_ == Kind::fixed_size || kind_ == Kind::child_view) size_ = size;
  style_state_.base = style_state_.base.with_preferred_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::min_size(Size size) && {
  if (placement_ || size.width == 0 || size.height == 0) {
    auto& zeros = ensure_placement().zeros;
    zeros.min_width = size.width == 0;
    zeros.min_height = size.height == 0;
  }
  style_state_.base = style_state_.base.with_min_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::max_size(Size size) && {
  style_state_.base = style_state_.base.with_max_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::min_w(float width) && {
  Size size = style_state_.base.min_size;
  size.width = width;
  if (placement_ || width == 0) ensure_placement().zeros.min_width = width == 0;
  style_state_.base = style_state_.base.with_min_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::min_h(float height) && {
  Size size = style_state_.base.min_size;
  size.height = height;
  if (placement_ || height == 0) ensure_placement().zeros.min_height = height == 0;
  style_state_.base = style_state_.base.with_min_size(size);
  return std::move(*this);
}

ElementBuilder ElementBuilder::max_w(float width) && {
  Size size = style_state_.base.max_size;
  size.width = width;
  return std::move(*this).max_size(size);
}

ElementBuilder ElementBuilder::max_h(float height) && {
  Size size = style_state_.base.max_size;
  size.height = height;
  return std::move(*this).max_size(size);
}

ElementBuilder ElementBuilder::size_pct(
    float width_percent,
    float height_percent) && {
  if (placement_) placement_->zeros.width = placement_->zeros.height = false;
  style_state_.base = style_state_.base.with_percentage_size(
      PercentageSize{.width = width_percent, .height = height_percent});
  return std::move(*this);
}

ElementBuilder ElementBuilder::w_pct(float percent) && {
  if (placement_) placement_->zeros.width = false;
  style_state_.base = style_state_.base.with_width_percent(percent);
  return std::move(*this);
}

ElementBuilder ElementBuilder::h_pct(float percent) && {
  if (placement_) placement_->zeros.height = false;
  style_state_.base = style_state_.base.with_height_percent(percent);
  return std::move(*this);
}

ElementBuilder ElementBuilder::padding(EdgeSizes edges) && {
  style_state_.base = style_state_.base.with_padding(edges);
  return std::move(*this);
}

ElementBuilder ElementBuilder::p(float value) && {
  return std::move(*this).padding(edges(value));
}

ElementBuilder ElementBuilder::px(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.left = value;
  edge_sizes.right = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::py(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.top = value;
  edge_sizes.bottom = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::pt(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.top = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::pr(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.right = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::pb(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.bottom = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::pl(float value) && {
  EdgeSizes edge_sizes = style_state_.base.padding;
  edge_sizes.left = value;
  return std::move(*this).padding(edge_sizes);
}

ElementBuilder ElementBuilder::margin(EdgeSizes edges) && {
  style_state_.base = style_state_.base.with_margin(edges);
  return std::move(*this);
}

ElementBuilder ElementBuilder::m(float value) && {
  return std::move(*this).margin(edges(value));
}

ElementBuilder ElementBuilder::mx(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.left = value;
  edge_sizes.right = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::my(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.top = value;
  edge_sizes.bottom = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::mt(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.top = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::mr(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.right = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::mb(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.bottom = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::ml(float value) && {
  EdgeSizes edge_sizes = style_state_.base.margin;
  edge_sizes.left = value;
  return std::move(*this).margin(edge_sizes);
}

ElementBuilder ElementBuilder::border_width(EdgeSizes edges) && {
  style_state_.base = style_state_.base.with_border_width(edges);
  return std::move(*this);
}

ElementBuilder ElementBuilder::border_1() && {
  return std::move(*this).border_width(edges(1.0F));
}

ElementBuilder ElementBuilder::gap(float value) && {
  if (flex_) {
    flex_->row_gap = flex_->column_gap = value;
    flex_->row_gap_percent = flex_->column_gap_percent = 0;
    flex_->row_gap_calculation = flex_->column_gap_calculation = {};
  }
  style_state_.base = style_state_.base.with_gap(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::align_items(AlignItems value) && {
  if (flex_) flex_->align_items = value == AlignItems::center ? FlexAlign::center :
      value == AlignItems::stretch ? FlexAlign::stretch :
      value == AlignItems::end ? FlexAlign::flex_end : FlexAlign::flex_start;
  style_state_.base = style_state_.base.with_align_items(value);
  if (grid_) {
    grid_->align_items = value == AlignItems::stretch ? GridAlign::stretch :
                         value == AlignItems::center ? GridAlign::center :
                         value == AlignItems::end ? GridAlign::end : GridAlign::start;
  }
  return std::move(*this);
}

ElementBuilder ElementBuilder::items_start() && {
  return std::move(*this).align_items(AlignItems::start);
}

ElementBuilder ElementBuilder::items_center() && {
  return std::move(*this).align_items(AlignItems::center);
}

ElementBuilder ElementBuilder::items_end() && {
  return std::move(*this).align_items(AlignItems::end);
}

ElementBuilder ElementBuilder::justify_content(JustifyContent value) && {
  if (flex_) flex_->justify_content = value == JustifyContent::center ? FlexAlign::center :
      value == JustifyContent::space_between ? FlexAlign::space_between :
      value == JustifyContent::end ? FlexAlign::flex_end : FlexAlign::flex_start;
  style_state_.base = style_state_.base.with_justify_content(value);
  if (grid_) {
    using D = GridDistribution;
    grid_->justify_content = value == JustifyContent::center ? D::center :
        value == JustifyContent::end ? D::end :
        value == JustifyContent::space_between ? D::space_between : D::start;
  }
  return std::move(*this);
}

ElementBuilder ElementBuilder::justify_start() && {
  return std::move(*this).justify_content(JustifyContent::start);
}

ElementBuilder ElementBuilder::justify_center() && {
  return std::move(*this).justify_content(JustifyContent::center);
}

ElementBuilder ElementBuilder::justify_end() && {
  return std::move(*this).justify_content(JustifyContent::end);
}

ElementBuilder ElementBuilder::justify_between() && {
  return std::move(*this).justify_content(JustifyContent::space_between);
}

ElementBuilder ElementBuilder::flex_grow(float value) && {
  if (flex_item_) flex_item_->grow = value;
  style_state_.base = style_state_.base.with_flex_grow(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::flex_shrink(float value) && {
  if (flex_item_) flex_item_->shrink = value;
  style_state_.base = style_state_.base.with_flex_shrink(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::flex_1() && {
  return std::move(*this).flex_grow(1.0F).flex_shrink(1.0F);
}

ElementBuilder ElementBuilder::layer(int value) && {
  style_state_.base = style_state_.base.with_layer(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::z_index(int value) && {
  if (placement_) placement_->z_index.reset();
  if (value == 0) {
    auto& p = ensure_placement();
    p.stack_level_zero = p.explicit_zero_z_index = true;
  }
  style_state_.base = style_state_.base.with_z_index(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::position(Position value) && {
  if (value == Position::relative) {
    auto& p = ensure_placement();
    p.relative_container = true;
    p.stack_level_zero = true;
  }
  style_state_.base = style_state_.base.with_position(value);
  return std::move(*this);
}

ElementBuilder ElementBuilder::absolute() && {
  return std::move(*this).position(Position::absolute);
}

ElementBuilder ElementBuilder::fixed() && {
  return std::move(*this).position(Position::fixed);
}

ElementBuilder ElementBuilder::relative() && {
  return std::move(*this).position(Position::relative);
}

ElementBuilder ElementBuilder::inset(EdgeSizes edges) && {
  ensure_placement().explicit_insets = {true, true, true, true};
  style_state_.base = style_state_.base.with_inset(edges);
  return std::move(*this);
}

ElementBuilder ElementBuilder::top(float value) && {
  EdgeSizes inset = style_state_.base.inset;
  inset.top = value;
  ensure_placement().explicit_insets.top = true;
  style_state_.base = style_state_.base.with_inset(inset);
  return std::move(*this);
}

ElementBuilder ElementBuilder::right(float value) && {
  EdgeSizes inset = style_state_.base.inset;
  inset.right = value;
  ensure_placement().explicit_insets.right = true;
  style_state_.base = style_state_.base.with_inset(inset);
  return std::move(*this);
}

ElementBuilder ElementBuilder::bottom(float value) && {
  EdgeSizes inset = style_state_.base.inset;
  inset.bottom = value;
  ensure_placement().explicit_insets.bottom = true;
  style_state_.base = style_state_.base.with_inset(inset);
  return std::move(*this);
}

ElementBuilder ElementBuilder::left(float value) && {
  EdgeSizes inset = style_state_.base.inset;
  inset.left = value;
  ensure_placement().explicit_insets.left = true;
  style_state_.base = style_state_.base.with_inset(inset);
  return std::move(*this);
}

} // namespace cgpui

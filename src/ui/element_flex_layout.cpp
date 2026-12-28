#include "cgpui/ui/element_layout_nodes.hpp"

#include "element_flex_stretch_internal.hpp"
#include "element_flex_cross_internal.hpp"
#include "element_flex_css_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "text_style_inheritance.hpp"

#include <algorithm>

namespace cgpui {

namespace {

[[nodiscard]] bool is_positioned_out_of_flow(Position position) {
  return position == Position::absolute || position == Position::fixed;
}

} // namespace

LayoutOutput FlexElement::layout(LayoutInput input) const {
  if (css_) {
    const auto margin = grid_detail::FlexBox::begin(*this, input);
    const auto result = flex_detail::layout_css(*this, input, inherited_text_style_, block_baselines_, fragment_slots_);
    return grid_detail::FlexBox::finish(*this, result, margin);
  }
  const bool row = direction_ == FlexDirection::row;
  const bool stretch = align_items_ == AlignItems::stretch;
  const Style child_text_style =
      merge_inherited_text_style(inherited_text_style_, box_style_);
  std::vector<Size> child_sizes;
  child_sizes.reserve(children_.size());
  Size content_size;
  float total_flex_grow = 0.0F;
  float total_flex_shrink = 0.0F;
  std::vector<std::size_t> relative_indices;
  relative_indices.reserve(children_.size());
  std::size_t relative_child_index = 0;
  for (std::size_t child_index = 0; child_index < children_.size();
       ++child_index) {
    const auto& child = children_[child_index];
    child->inherit_text_style(child_text_style);
    LayoutInput child_input = input;
    child_input.constraints = {};
    if (stretch)
      child_input.constraints = flex_stretch_constraints(*child, row, box_style_, input.constraints);
    const LayoutOutput child_output = child->layout(child_input);
    child_sizes.push_back(child_output.size);
    if (is_positioned_out_of_flow(child->position())) {
      continue;
    }
    relative_indices.push_back(child_index);
    if (relative_child_index > 0) {
      if (direction_ == FlexDirection::row) {
        content_size.width += gap_;
      } else {
        content_size.height += gap_;
      }
    }
    total_flex_grow += std::max(0.0F, child->flex_grow());
    total_flex_shrink += std::max(0.0F, child->flex_shrink());

    if (direction_ == FlexDirection::row) {
      content_size.width += child_output.size.width;
      content_size.height =
          std::max(content_size.height, child_output.size.height);
    } else {
      content_size.width =
          std::max(content_size.width, child_output.size.width);
      content_size.height += child_output.size.height;
    }
    relative_child_index += 1;
  }

  const auto basis = resolve_stack_box(content_size, box_style_, input.constraints);
  const float output_main = row ? basis.content.width : basis.content.height;
  const float content_main = row ? content_size.width : content_size.height;
  std::vector<Size> measured_sizes = child_sizes;
  const float positive_free_space = std::max(0.0F, output_main - content_main);
  const float overflow_space = std::max(0.0F, content_main - output_main);
  for (std::size_t index = 0; index < child_sizes.size(); ++index) {
    if (is_positioned_out_of_flow(children_[index]->position())) {
      continue;
    }
    Size& child_size = child_sizes[index];
    float child_main = row ? child_size.width : child_size.height;
    if (positive_free_space > 0.0F && total_flex_grow > 0.0F) {
      child_main +=
          positive_free_space *
          (std::max(0.0F, children_[index]->flex_grow()) / total_flex_grow);
    } else if (overflow_space > 0.0F && total_flex_shrink > 0.0F) {
      child_main -=
          overflow_space *
          (std::max(0.0F, children_[index]->flex_shrink()) /
           total_flex_shrink);
      child_main = std::max(0.0F, child_main);
    }
    (row ? child_size.width : child_size.height) = child_main;
  }

  const auto box = resolve_flex_cross(*this, input, content_size, relative_indices, measured_sizes, child_sizes);
  const float output_cross = row ? box.content.height : box.content.width;
  const LayoutOutput output{.size = box.outer};
  set_layout_bounds({.origin = output.origin, .size = output.size});

  float laid_out_main = 0.0F;
  for (std::size_t relative_index = 0; relative_index < relative_indices.size();
       ++relative_index) {
    const std::size_t index = relative_indices[relative_index];
    laid_out_main += row ? child_sizes[index].width : child_sizes[index].height;
    if (relative_index + 1 < relative_indices.size()) {
      laid_out_main += gap_;
    }
  }
  const float free_space = std::max(0.0F, output_main - laid_out_main);
  float main_offset = 0.0F;
  float extra_gap = 0.0F;
  if (justify_content_ == JustifyContent::center) {
    main_offset = free_space / 2.0F;
  } else if (justify_content_ == JustifyContent::end) {
    main_offset = free_space;
  } else if (justify_content_ == JustifyContent::space_between &&
             relative_indices.size() > 1) {
    extra_gap = free_space / static_cast<float>(relative_indices.size() - 1);
  }

  float cursor = main_offset;
  for (std::size_t relative_index = 0; relative_index < relative_indices.size();
       ++relative_index) {
    const std::size_t index = relative_indices[relative_index];
    const Size child_size = child_sizes[index];
    const float child_cross = row ? child_size.height : child_size.width;
    float cross_offset = 0.0F;
    if (align_items_ == AlignItems::center) {
      cross_offset = std::max(0.0F, output_cross - child_cross) / 2.0F;
    } else if (align_items_ == AlignItems::end) {
      cross_offset = std::max(0.0F, output_cross - child_cross);
    }

    // Stretch can change the hypothetical size after the cross-axis probe.
    const Size measured = measured_sizes[index];
    if (child_size.width != measured.width ||
        child_size.height != measured.height) {
      LayoutInput final_input = input;
      final_input.constraints = {
          .min_size = child_size,
          .max_size = child_size,
      };
      (void)children_[index]->layout(final_input);
    }
    children_[index]->place_layout(Rect{
        .origin =
            row ? Point{.x = box.content_offset.x + cursor,
                        .y = box.content_offset.y + cross_offset}
                : Point{.x = box.content_offset.x + cross_offset,
                        .y = box.content_offset.y + cursor},
        .size = child_size,
    });

    cursor += row ? child_size.width : child_size.height;
    if (relative_index + 1 < relative_indices.size()) {
      cursor += gap_ + extra_gap;
    }
  }
  for (std::size_t index = 0; index < children_.size(); ++index) {
    if (!is_positioned_out_of_flow(children_[index]->position())) {
      continue;
    }
    children_[index]->place_layout(Rect{
        .origin = absolute_origin(output.size, children_[index]->inset()),
        .size = child_sizes[index],
    });
  }
  return output;
}

} // namespace cgpui

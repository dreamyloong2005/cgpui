#include "cgpui/ui/element_style_nodes.hpp"

#include "element_layer_ordering.hpp"
#include "element_grid_descendant_image_internal.hpp"
#include "element_grid_visual_internal.hpp"
#include "element_grid_host_layers_internal.hpp"
#include "element_flex_layers_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_tree_owned_dispatch_internal.hpp"
#include "element_stack_box_internal.hpp"
#include "text_style_inheritance.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace cgpui {

namespace {

[[nodiscard]] LayoutConstraints merge_style_constraints(
    LayoutConstraints constraints,
    const Style& style) {
  constraints.min_size.width =
      std::max(constraints.min_size.width, style.min_size.width);
  constraints.min_size.height =
      std::max(constraints.min_size.height, style.min_size.height);
  constraints.max_size.width =
      std::min(constraints.max_size.width, style.max_size.width);
  constraints.max_size.height =
      std::min(constraints.max_size.height, style.max_size.height);
  constraints.max_size.width =
      std::max(constraints.max_size.width, constraints.min_size.width);
  constraints.max_size.height =
      std::max(constraints.max_size.height, constraints.min_size.height);
  return constraints;
}

[[nodiscard]] float resolve_percentage_axis(
    std::optional<float> percent,
    float fallback,
    float parent_max) {
  if (!percent.has_value() || !std::isfinite(parent_max)) {
    return fallback;
  }
  return std::max(0.0F, parent_max * (*percent / 100.0F));
}

[[nodiscard]] Size resolve_percentage_size(
    Size fallback,
    const PercentageSize& percentage_size,
    LayoutConstraints constraints) {
  return Size{
      .width = resolve_percentage_axis(
          percentage_size.width,
          fallback.width,
          constraints.max_size.width),
      .height = resolve_percentage_axis(
          percentage_size.height,
          fallback.height,
          constraints.max_size.height),
  };
}

[[nodiscard]] bool is_positioned_out_of_flow(Position position) {
  return position == Position::absolute || position == Position::fixed;
}

} // namespace

StyledElement::StyledElement(Style style, std::unique_ptr<Element> child)
    : style_state_(StyleState{.base = std::move(style)}) {
  if (child != nullptr) {
    children_.push_back(std::move(child));
  }
}

StyledElement::StyledElement(
    Style style,
    std::vector<std::unique_ptr<Element>> children)
    : style_state_(StyleState{.base = std::move(style)}),
      children_(std::move(children)) {}

StyledElement::StyledElement(
    StyleState style_state,
    std::unique_ptr<Element> child)
    : style_state_(std::move(style_state)) {
  if (child != nullptr) {
    children_.push_back(std::move(child));
  }
}

StyledElement::StyledElement(
    StyleState style_state,
    std::vector<std::unique_ptr<Element>> children)
    : style_state_(std::move(style_state)),
      children_(std::move(children)) {}

const Style& StyledElement::style() const {
  return grid_box_ ? *grid_box_ : style_state_.base;
}

void StyledElement::set_box_style(Style style) {
  style_state_.base = std::move(style);
  grid_box_.reset();
}

const StyleState& StyledElement::style_state() const {
  return style_state_;
}

const StyleClasses& StyledElement::style_classes() const {
  return style_classes_;
}

const StyleOverlay& StyledElement::inline_style() const {
  return inline_style_;
}

void StyledElement::set_style_classes(StyleClasses classes) {
  style_classes_ = std::move(classes);
}

void StyledElement::set_inline_style(StyleOverlay style) {
  inline_style_ = std::move(style);
}

Style StyledElement::resolved_style(
    const StyleCascade& cascade,
    StyleStateFlags flags) const {
  return cgpui::resolved_style(
      cascade,
      style_state_,
      style_classes_,
      inline_style_,
      flags);
}

Style StyledElement::resolved_style(
    const StyleCascade& cascade,
    StyleStateFlags flags,
    const Theme& theme) const {
  return cgpui::resolved_style(
      cascade,
      style_state_,
      style_classes_,
      inline_style_,
      flags,
      theme);
}

Element* StyledElement::child() {
  return children_.empty() ? nullptr : children_.front().get();
}

const Element* StyledElement::child() const {
  return children_.empty() ? nullptr : children_.front().get();
}

std::vector<std::unique_ptr<Element>>& StyledElement::children() {
  return children_;
}

const std::vector<std::unique_ptr<Element>>& StyledElement::children() const {
  return children_;
}

Style StyledElement::child_text_style() const {
  return merge_inherited_text_style(inherited_text_style_, style());
}

LayoutOutput StyledElement::layout(LayoutInput input) const {
  flex_border_box_ = false;
  const Style& base_style = style();
  const Style child_text_style = this->child_text_style();
  Size content_size = base_style.preferred_size;
  // An exact allocation (e.g. a grid cell) stretches this box, not every
  // descendant. Keep loose axes unchanged, including scroll viewport limits.
  LayoutInput child_input = input;
  auto& limits = child_input.constraints;
  const Size content_limit = stack_box_content_rect(
      {.size = limits.max_size}, base_style).size;
  if (limits.min_size.width == limits.max_size.width) {
    limits.min_size.width = 0;
    limits.max_size.width = content_limit.width;
  }
  if (limits.min_size.height == limits.max_size.height) {
    limits.min_size.height = 0;
    limits.max_size.height = content_limit.height;
  }
  if (!children_.empty()) {
    float child_y = 0.0F;
    float content_width = 0.0F;
    float content_height = 0.0F;
    std::size_t flow_child_count = 0;
    for (const auto& child_ptr : children_) {
      Element& child = *child_ptr;
      child.inherit_text_style(child_text_style);
      if (is_positioned_out_of_flow(child.position())) {
        continue;
      }
      if (flow_child_count > 0) {
        child_y += base_style.gap;
      }
      const LayoutOutput child_output = input.parent_tracks
          ? grid_detail::layout_grid_block_child(child, child_input, input.constraints)
          : child.layout(child_input);
      child.place_layout(Rect{
          .origin =
              {
                  .x = base_style.margin.left + base_style.padding.left,
                  .y = base_style.margin.top + base_style.padding.top + child_y,
              },
          .size = child_output.size,
      });
      content_width = std::max(content_width, child_output.size.width);
      content_height = child_y + child_output.size.height;
      child_y = content_height;
      flow_child_count += 1;
    }
    if (flow_child_count > 0) {
      content_size = Size{
          .width = content_width,
          .height = content_height,
      };
    }
  }
  content_size = resolve_percentage_size(
      content_size,
      base_style.percentage_size,
      input.constraints);
  const Size preferred{
      .width = content_size.width + base_style.padding.left +
               base_style.padding.right + base_style.margin.left +
               base_style.margin.right,
      .height = content_size.height + base_style.padding.top +
                base_style.padding.bottom + base_style.margin.top +
                base_style.margin.bottom,
  };
  const LayoutOutput output{
      .size = constrain_size(
          preferred,
          merge_style_constraints(input.constraints, base_style)),
  };
  set_layout_bounds(Rect{
      .origin = output.origin,
      .size = output.size,
  });
  for (const auto& child_ptr : children_) {
    Element& child = *child_ptr;
    if (!is_positioned_out_of_flow(child.position())) {
      continue;
    }
    child.inherit_text_style(child_text_style);
    const LayoutOutput child_output = child.layout(child_input);
    child.place_layout(Rect{
        .origin = absolute_origin(output.size, child.inset()),
        .size = child_output.size,
    });
  }
  return output;
}

void StyledElement::inherit_text_style(const Style& style) {
  inherited_text_style_ = inherited_text_style(style);
}

ElementId StyledElement::hit_test(Point point) const {
  const auto bounds = grid_detail::border_bounds(*this, grid_box_ != nullptr);
  const grid_detail::HostLayers scope(*this, grid_detail::Traversal::hit);
  bool outside = false;
  if (style().overflow == Overflow::hidden) {
    if (!bounds.has_value()) {
      return {};
    }
    const Rect clip_bounds =
        style().clip_rect.has_value() ? *style().clip_rect : *bounds;
    outside = !contains(clip_bounds, point);
    if (outside && !scope.separates_overflow()) return {};
    if (flex_border_box_ && !scope.separates_overflow() &&
        !contains(flex_detail::BlockClip::descendants(style(), *bounds, flex_item().scrollbar_gutters), point))
      return !outside && contains(*bounds, point) ? id() : ElementId{};
  }

  const flex_detail::Layers flex_scope(*this, grid_detail::Traversal::hit);
  if (const auto clip = grid_detail::containment_clip(*this, bounds); clip && !contains(*clip, point))
    return !outside && contains(*bounds, point) ? id() : ElementId{};
  for (const Element* child : hit_test_ordered_children(children_, this)) {
    if (const auto clip = scope.clip(child); clip && !contains(*clip, point)) continue;
    const ElementId child_hit = child->hit_test(point);
    if (child_hit.value != 0) {
      return child_hit;
    }
  }
  return !outside && bounds && contains(*bounds, point) ? id() : ElementId{};
}

EventResult StyledElement::handle_event(
    const PlatformEvent& event,
    const ElementEventContext& context) {
  if (flex_detail::OwnedRouteDispatch::routed(*this, context.target_element_id))
    return EventResult::unhandled();
  const grid_detail::HostLayers scope(*this, grid_detail::Traversal::event);
  for (Element* child : event_ordered_children(children_, this)) {
    if (!child->enabled()) {
      continue;
    }
    const EventResult result = child->handle_event(event, context);
    if (result.consumed || result.cancelled) {
      return result;
    }
  }
  return EventResult::unhandled();
}

int StyledElement::z_index() const {
  return style().z_index;
}

int StyledElement::layer() const {
  return style().layer;
}

} // namespace cgpui

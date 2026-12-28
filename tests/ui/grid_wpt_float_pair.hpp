#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// Two equal solid floats in an absolutely positioned block formatting
// context. The native available width, not the adapter, determines wrapping.
class FloatPair final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit FloatPair(const Box& b) : StyledElement(style_for(b)), box_(b) {
    if (!b.get("absolute") || !(b.get("float_width") > 0 && b.get("float_height") > 0) ||
        !b.values.contains("first_r") || !b.values.contains("second_r") || b.values.contains("child_count"))
      throw std::runtime_error("invalid absolute float pair");
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return inset() + box_.get("float_width");
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const float width = 2 * box_.get("float_width") + inset();
    const float height = box_.get("float_height") * (width > input.constraints.max_size.width ? 2 : 1);
    const auto size = cgpui::constrain_size({width, height + style().margin.top}, input.constraints);
    set_layout_bounds({.size = size});
    return {.size = size};
  }

  void paint(cgpui::PaintList& list) const override {
    StyledElement::paint(list);
    const auto [origin, size] = layout_bounds().value();
    const float w = box_.get("float_width"), h = box_.get("float_height");
    const bool right = box_.get("float_right") != 0;
    const float x = origin.x + (right ? size.width - w : inset());
    const float y = origin.y + style().margin.top;
    const bool wrap = size.width < inset() + 2 * w;
    list.fill_rect({{x, y}, {w, h}}, box_color(box_, "first_"));
    list.fill_rect({{x + (wrap ? 0 : right ? -w : w), y + (wrap ? h : 0)}, {w, h}}, box_color(box_, "second_"));
  }

 private:
  Box box_;
  float inset() const { return style().margin.left + style().padding.left; }
};

// The in-flow item is a static block with a content-box background.
// It contributes only its own edges; its child belongs to the ancestor Grid.
class FloatAnchor final : public cgpui::StyledElement, public cgpui::GridPositioningHost {
 public:
  FloatAnchor(const Box& b, cgpui::AnyElement child)
      : StyledElement(style_for(b), std::move(child)), box_(b) {
    if (b.get("child_count") != 1 || !b.values.contains("content_fill_r") ||
        !dynamic_cast<const FloatPair*>(children().front().get()))
      throw std::runtime_error("expected one absolute float box");
  }

  std::optional<cgpui::Point> grid_static_position(const cgpui::Element& child) const override {
    return cgpui::Point{grid_static_from_right(child) ? layout_bounds().value().size.width : style().padding.left, 0};
  }

  bool grid_static_from_right(const cgpui::Element&) const override { return box_.get("anchor_right") != 0; }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto size = cgpui::constrain_size({style().padding.left, 0}, input.constraints);
    set_layout_bounds({.size = size});
    return {.size = size};
  }

  void paint(cgpui::PaintList& list) const override {
    const auto [p,s] = layout_bounds().value();
    const float left = style().padding.left;
    if (s.width > left)
      list.fill_rect({{p.x + left, p.y}, {s.width - left, s.height}}, box_color(box_, "content_fill_"));
    StyledElement::paint(list);
  }

 private:
  Box box_;
};

} // namespace grid_wpt

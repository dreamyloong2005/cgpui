#pragma once

#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/style_cascade.hpp"

#include <memory>
#include <vector>

namespace cgpui {

namespace grid_detail { class Layout; struct FragmentPaint; }
namespace flex_detail { struct BlockClip; }

class StyledElement : public Element {
 public:
  explicit StyledElement(Style style, std::unique_ptr<Element> child = {});
  explicit StyledElement(
      Style style,
      std::vector<std::unique_ptr<Element>> children);
  explicit StyledElement(
      StyleState style_state,
      std::unique_ptr<Element> child = {});
  explicit StyledElement(
      StyleState style_state,
      std::vector<std::unique_ptr<Element>> children);

  [[nodiscard]] const Style& style() const;
  void set_box_style(Style style);
  [[nodiscard]] const StyleState& style_state() const;
  [[nodiscard]] const StyleClasses& style_classes() const;
  [[nodiscard]] const StyleOverlay& inline_style() const;
  void set_style_classes(StyleClasses classes);
  void set_inline_style(StyleOverlay style);
  [[nodiscard]] Style resolved_style(
      const StyleCascade& cascade,
      StyleStateFlags flags) const;
  [[nodiscard]] Style resolved_style(
      const StyleCascade& cascade,
      StyleStateFlags flags,
      const Theme& theme) const;
  [[nodiscard]] Element* child();
  [[nodiscard]] const Element* child() const;
  [[nodiscard]] std::vector<std::unique_ptr<Element>>& children();
  [[nodiscard]] const std::vector<std::unique_ptr<Element>>& children() const;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void paint(PaintList& paint_list) const override;
  void inherit_text_style(const Style& style) override;
  [[nodiscard]] ElementId hit_test(Point point) const override;
  [[nodiscard]] EventResult handle_event(
      const PlatformEvent& event,
      const ElementEventContext& context) override;
  [[nodiscard]] int z_index() const override;
  [[nodiscard]] int layer() const override;

 protected:
  [[nodiscard]] Style child_text_style() const;
  void offset_layout_children(Point delta) const override;

 private:
  friend class grid_detail::Layout;
  friend struct grid_detail::FragmentPaint;
  void paint_layers(PaintList& list, const Rect* decoration) const;
  friend struct flex_detail::BlockClip;
  mutable bool flex_border_box_ = false;
  mutable std::unique_ptr<Style> grid_box_;
  StyleState style_state_;
  StyleClasses style_classes_;
  StyleOverlay inline_style_;
  Style inherited_text_style_;
  std::vector<std::unique_ptr<Element>> children_;
};

} // namespace cgpui

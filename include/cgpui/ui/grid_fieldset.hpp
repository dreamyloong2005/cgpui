#pragma once

#include "cgpui/ui/element_grid.hpp"

namespace cgpui {

// HTML §15.3.12, when there is no rendered legend. Supply the resolved
// outer box, including any UA margins/border, and the fieldset's Grid
// declaration. The anonymous content box owns all non-legend children,
// padding, overflow and tracks. Only the fieldset is a parent Grid item.
class GridFieldsetElement final : public StyledElement {
 public:
  explicit GridFieldsetElement(GridTemplate grid, Style box, std::vector<AnyElement> content = {});
  [[nodiscard]] GridElement& content();
  [[nodiscard]] const GridElement& content() const;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void inherit_text_style(const Style& style) override;

  // CGPUI retains margin-box coordinates for Grid track assignment.
  // This is the anonymous box inside the fieldset's border edges.
  [[nodiscard]] std::optional<Rect> content_bounds() const;
  [[nodiscard]] EdgeSizes used_margin() const;

 private:
  using StyledElement::children;
  using StyledElement::child;
};

} // namespace cgpui

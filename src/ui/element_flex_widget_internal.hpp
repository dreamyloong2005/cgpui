#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

void widget_constraints(LayoutInput& input, const Element* e, const Item& item, const Context& ctx);

struct TextBox {
  static void placed(const Element& item);
};

struct ImageBox {
  static void placed(const Element& item, float inline_basis);
};

} // namespace cgpui::flex_detail

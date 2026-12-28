#pragma once

#include "cgpui/ui/flex_css.hpp"
#include "cgpui/ui/element_builder_core.hpp"

#include <stdexcept>

namespace absolute_cases {

inline void outer_alignment() {
  using namespace cgpui;
  for (const auto size : {30.f, 90.f, 150.f}) {
    auto root = div().css_flex({}).relative().size(120, 30).child(div().w(60))
        .child(div().css_flex({.direction=FlexFlow::column}).size(40, 20)
            .child(div().absolute().size(size, 8).flex_item({.align_self=FlexAlign::center, .safe_self=true}))).build();
    (void)root->layout({});
    const auto& flex = *dynamic_cast<FlexElement&>(*root).children()[1];
    const auto bounds = dynamic_cast<const FlexElement&>(flex).children()[0]->layout_bounds().value();
    // The static center is at 20. The closer outer edge is 60, so the
    // centered area spans [-20,60] even though the flex box is [0,40].
    if (bounds.origin.x != (size == 30 ? 65.f : 40.f))
      throw std::runtime_error("incorrect outer-CB safety");
  }
}

inline void justify_self_static() {
  using namespace cgpui;
  for (const auto word : {"auto", "normal", "start", "end", "left", "right", "center",
                          "last baseline", "self-start", "flex-end", "safe center"}) {
    const auto source = std::string("justify-self:") + word;
    auto parsed = parse_flex_item(source);
    if (!parsed || !flex_css_value(source, "justify-self") || parsed->align_self != FlexAlign::automatic)
      throw std::runtime_error("invalid justify-self or changed cross alignment");
    auto root = div().css_flex({.justify_content=FlexAlign::center}).size(40, 10)
        .child(div().absolute().size(10, 8).flex_item(*parsed)).build();
    (void)root->layout({});
    if (dynamic_cast<FlexElement&>(*root).children()[0]->layout_bounds()->origin.x != 15)
      throw std::runtime_error("justify-self changed the hypothetical flex item");
  }
  if (parse_flex_item("justify-self:space-between"))
    throw std::runtime_error("invalid distributed self alignment");
}

} // namespace absolute_cases

#pragma once

#include "flex_wpt_boxes.hpp"
#include "cgpui/ui/flex_scroll.hpp"

namespace flex_wpt::crash_detail {

struct Gutter {
  cgpui::Element* target = nullptr;
  bool both = false;

  void prepare(Box& box, bool vertical) {
    if (vertical == box.flex) throw std::runtime_error("unexpected classic scroll host");
    both = vertical;
    box.placement.scrollable_x = box.placement.scrollable_y = true;
    box.style.overflow = cgpui::Overflow::hidden;
    box.item.scrollbar_gutters = {both ? 15.f : 0.f, 15.f};
  }

  std::string check() const {
    if (!target) return {};
    const auto metric = css_detail::checked(cgpui::flex_scroll_metrics(*target));
    const auto size = target->layout_bounds().value().size;
    const auto gutters = target->flex_item().scrollbar_gutters;
    if (!(gutters.height > 0) || (both && !(gutters.width > 0)) ||
        (both ? size.width || metric.client.width : size.height || metric.client.height))
      throw std::runtime_error("zero-sized scrollport was not exercised");
    if (!both) {
      const auto& children = dynamic_cast<const cgpui::FlexElement&>(*target).children();
      if (children.size() != 1 || !children[0]->layout_bounds() || children[0]->layout_bounds()->size.height < 0)
        throw std::runtime_error("missing anonymous scroll content");
    }
    return both ? " gutter-both" : " gutter-x";
  }
};

} // namespace flex_wpt::crash_detail

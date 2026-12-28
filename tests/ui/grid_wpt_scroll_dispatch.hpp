#pragma once

#include "grid_wpt_scrollport.hpp"
#include "grid_wpt_scroll_basis.hpp"
#include "grid_wpt_document_scroll.hpp"
#include "grid_wpt_sticky_scroll.hpp"
#include "grid_wpt_overflow_flex.hpp"
#include "grid_wpt_lane_scrollport.hpp"
#include "grid_wpt_lane_overflow.hpp"
#include "grid_wpt_lane_nested_scroll.hpp"
namespace grid_wpt {

inline std::optional<std::string> scroll_host(const Request& r, const std::string& source) {
  if (r.property == "grid-scroll-basis") return scroll_basis(r, source);
  if (r.property == "lane-scrollport") return scrollport_paint(r, source);
  if (r.property == "lane-overflow") return lane_overflow(r, source);
  if (r.property == "lane-nested-scroll") return lane_nested_scroll(r);
  if (r.property.starts_with("grid-scroll-document")) return document_scroll(r, source);
  if (r.property == "sticky-scroll" || r.property == "sticky-block") return sticky_scroll(r, source);
  if (r.property == "overflow-flex") return overflow_flex(r, source);
  if (r.property.starts_with("grid-scroll-")) return grid_scroll_paint(r, source);
  return {};
}

} // namespace grid_wpt

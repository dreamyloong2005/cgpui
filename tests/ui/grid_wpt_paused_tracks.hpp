#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/grid_layout.hpp"

namespace grid_wpt {

inline cgpui::GridTemplate paint_template(const Request& request, const std::string& css) {
  using namespace cgpui;
  auto from = checked(parse_grid_template(css, request.context));
  if (request.property != "paused-tracks") return from;
  if (request.kind != "reftest" || request.to.empty() || !(request.progress > 0 && request.progress < 1))
    throw std::runtime_error("missing paused track animation");
  const auto to = checked(parse_grid_template(request.to, request.context));
  return interpolate_grid(from, to, request.progress);
}

} // namespace grid_wpt

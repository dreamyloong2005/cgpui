#pragma once

#include "flex_wpt_fields.hpp"
#include "cgpui/ui/paint.hpp"

#include <numbers>

namespace flex_wpt::crash_detail {

inline void read_host(std::istream& in, Box& b, const std::string& op) {
  using namespace cgpui;
  if (op == "@contain-size-layout") {
    if (!b.flex || b.style.position != Position::absolute)
      throw std::runtime_error("expected a contained flex box");
    b.item.containment = css_detail::checked(parse_grid_template("contain:size layout")).containment;
    return;
  }
  float amount;
  if (!(in >> amount) || !std::isfinite(amount)) throw std::runtime_error("invalid transform");
  if (op == "@translate-x" && b.flex) {
    b.style.transform = AffineTransform::translation(amount, 0);
  } else if (op == "@rotate" && b.block_host) {
    const auto radians = amount * std::numbers::pi_v<float> / 180.f;
    const auto c = std::cos(radians), s = std::sin(radians);
    b.style.transform = {.scale_x=c, .skew_y=s, .skew_x=-s, .scale_y=c};
  } else throw std::runtime_error("unrecognized crash host");
}

} // namespace flex_wpt::crash_detail

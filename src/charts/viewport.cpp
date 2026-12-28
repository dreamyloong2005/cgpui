#include "cgpui/charts/scale.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::charts {
namespace {

bool valid(Range range) {
  return std::isfinite(range.low) && std::isfinite(range.high) && range.low < range.high;
}

// Place a view of the requested width around a fixed point, translating
// rather than squeezing it if one edge would extend beyond the domain.
Range place(Range domain, Range source, double factor, double pivot, double anchor) {
  const auto whole = domain;
  double width = (source.high - source.low) / factor;
  const bool half = !std::isfinite(width);
  if (half) {
    // Compute in half-scale units when the width itself exceeds DBL_MAX.
    const double span = source.high - source.low;
    width = (std::isfinite(span) ? span * 0.5 : source.high * 0.5 - source.low * 0.5) / factor;
    domain.low *= 0.5;
    domain.high *= 0.5;
    pivot *= 0.5;
  }
  if (width >= domain.high - domain.low) return whole;
  Range view{std::fma(-anchor, width, pivot), std::fma(1 - anchor, width, pivot)};
  if (view.low < domain.low) view = {domain.low, domain.low + width};
  if (view.high > domain.high) view = {domain.high - width, domain.high};
  view.low = std::max(view.low, domain.low);
  return half ? Range{view.low * 2, view.high * 2} : view;
}

} // namespace

Range Viewport::domain() const { return domain_; }
Range Viewport::visible() const { return visible_; }

void Viewport::set_domain(Range domain, bool reset_view) {
  const auto next = Scale(domain).domain();
  if (!initialized_ || reset_view || visible_ == domain_) {
    visible_ = next;
  } else if (next != domain_) {
    if (visible_.high == domain_.high || visible_.high > next.high)
      visible_ = place(next, visible_, 1, next.high, 1);
    else if (visible_.low < next.low)
      visible_ = place(next, visible_, 1, next.low, 0);
    if (!valid(visible_)) visible_ = next;
  }
  initialized_ = true;
  domain_ = next;
}

bool Viewport::show(Range visible) {
  if (!valid(visible)) return false;
  if (visible.low < domain_.low || visible.high > domain_.high)
    visible = place(domain_, visible, 1, visible.low, 0);
  if (!valid(visible) || visible == visible_) return false;
  visible_ = visible;
  return true;
}

bool Viewport::zoom(double factor, double anchor) {
  if (!std::isfinite(factor) || factor <= 0 || factor == 1 ||
      !std::isfinite(anchor) || anchor < 0 || anchor > 1) return false;
  if (factor < 1 && visible_ == domain_) return false;
  const auto pivot = Scale(visible_).value(anchor);
  return show(place(domain_, visible_, factor, pivot, anchor));
}

bool Viewport::pan(double fraction) {
  if (!std::isfinite(fraction) || fraction == 0 ||
      (fraction < 0 && visible_.low == domain_.low) ||
      (fraction > 0 && visible_.high == domain_.high)) return false;
  return show(place(domain_, visible_, 1, Scale(visible_).value(fraction), 0));
}

bool Viewport::reset() { return show(domain_); }

} // namespace cgpui::charts

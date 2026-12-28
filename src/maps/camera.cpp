#include "cgpui/maps/camera.hpp"
#include "camera_internal.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cgpui::maps {
namespace {
constexpr double pi = std::numbers::pi;
constexpr double pole = 85.0511287798066;

double wrap(double x) {
  const auto unit = x - std::floor(x);
  return unit < 1 ? unit : 0; // Rounding a small negative input can yield 1.
}
} // namespace

double detail::mercator_x(double lon) {
  return wrap(std::remainder(lon, 360.0) / 360.0 + 0.5);
}

double detail::mercator_y(double lat) {
  if (lat >= pole) return 0;
  if (lat <= -pole) return 1;
  return std::clamp(0.5 - std::asinh(std::tan(lat * pi / 180)) / (2 * pi), 0.0, 1.0);
}

namespace {
Geo geographic(double x, double y) {
  const auto angle = (0.5 - std::clamp(y, 0.0, 1.0)) * (2 * pi);
  return {(wrap(x) - 0.5) * 360, std::atan(std::sinh(angle)) * 180 / pi};
}

bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }
double mid_x(Rect r) { return r.origin.x + r.size.width * 0.5; }
double mid_y(Rect r) { return r.origin.y + r.size.height * 0.5; }
double world(double zoom) { return 256 * std::exp2(zoom); }
} // namespace

void MapCamera::layout(Rect bounds) {
  const auto [w, h] = bounds.size;
  const auto [x, y] = bounds.origin;
  if (!(w > 0 && w <= 12'288 && h > 0 && h <= 12'288 &&
        std::abs(x) <= 1'048'576 && std::abs(y) <= 1'048'576 && x + w > x && y + h > y)) {
    bounds_ = {};
    return;
  }
  bounds_ = bounds;
}

Rect MapCamera::bounds() const { return bounds_; }
Geo MapCamera::center() const { return geographic(x_, y_); }
double MapCamera::zoom() const { return zoom_; }
double MapCamera::world_width() const { return world(zoom_); }

bool MapCamera::set(Geo center, double zoom) {
  if (!std::isfinite(center.lon) || !std::isfinite(center.lat) || !std::isfinite(zoom))
    return false;
  x_ = detail::mercator_x(center.lon);
  y_ = detail::mercator_y(center.lat);
  zoom_ = std::clamp(zoom, 0.0, 20.0);
  return true;
}

Point MapCamera::project(Geo geo) const {
  if (!bounds_.size.width || !std::isfinite(geo.lon) || !std::isfinite(geo.lat)) return {};
  const auto width = world_width();
  const auto dx = std::remainder(detail::mercator_x(geo.lon) - x_, 1.0);
  return {static_cast<float>(mid_x(bounds_) + dx * width),
          static_cast<float>(mid_y(bounds_) + (detail::mercator_y(geo.lat) - y_) * width)};
}

Geo MapCamera::unproject(Point point) const {
  if (!bounds_.size.width || !finite(point)) return center();
  const auto width = world_width();
  return geographic(x_ + (point.x - mid_x(bounds_)) / width,
                    y_ + (point.y - mid_y(bounds_)) / width);
}

bool MapCamera::zoom_at(double delta, Point anchor) {
  if (!bounds_.size.width || !finite(anchor) || !std::isfinite(delta)) return false;
  const auto next = std::clamp(zoom_ + delta, 0.0, 20.0);
  if (next == zoom_) return false;
  // Retain the world coordinate under the anchor, except at the polar stops.
  const auto change = 1 / world_width() - 1 / world(next);
  x_ = wrap(x_ + (anchor.x - mid_x(bounds_)) * change);
  y_ = std::clamp(y_ + (anchor.y - mid_y(bounds_)) * change, 0.0, 1.0);
  zoom_ = next;
  return true;
}

bool MapCamera::drag(Point delta) {
  if (!bounds_.size.width || !finite(delta)) return false;
  const auto width = world_width();
  const auto x = wrap(x_ - std::remainder(delta.x, width) / width);
  const auto y = std::clamp(y_ - delta.y / width, 0.0, 1.0);
  if (x == x_ && y == y_) return false;
  x_ = x;
  y_ = y;
  return true;
}

} // namespace cgpui::maps

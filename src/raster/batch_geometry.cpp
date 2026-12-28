#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::raster {
namespace {

bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }

// Clamp in double before integer conversion, including off-screen endpoints
// at the limits of finite float. All raster intervals are half-open.
unsigned clip(double v, unsigned extent) {
  return static_cast<unsigned>(std::clamp(v, 0.0, static_cast<double>(extent)));
}

double square(double x) { return x * x; }

struct Edge {
  double top, bottom, slope = 0, intercept = 0;
  Edge(Point a, Point b) {
    // Always evaluate a shared edge in the same direction. The determinant
    // avoids cancellation in x0 + (y - y0) * slope for distant endpoints.
    if (a.y > b.y) std::swap(a, b);
    top = a.y;
    bottom = b.y;
    if (top == bottom) return;
    slope = (static_cast<double>(b.x) - a.x) / (bottom - top);
    intercept = (a.x * bottom - b.x * top) / (bottom - top);
  }
};

} // namespace

void Batch::line(Point a, Point b, float width, Color color) {
  if (bitmap.pixels.empty() || !finite(a) || !finite(b) ||
      !std::isfinite(width) || width <= 0) return;
  if (a.x == b.x && a.y == b.y) return dot(a, width / 2, color);
  const auto source = ink(color);
  if (!source[3]) return;
  // Walk only a stroke-wide band along the longer axis. Compute distances
  // against the original segment, so clipping never adds a false end cap.
  const bool flip = std::abs(static_cast<double>(b.x) - a.x) <
                    std::abs(static_cast<double>(b.y) - a.y);
  if (flip) {
    std::swap(a.x, a.y);
    std::swap(b.x, b.y);
  }
  if (a.x > b.x) std::swap(a, b);
  const unsigned major = flip ? bitmap.height : bitmap.width;
  const unsigned minor = flip ? bitmap.width : bitmap.height;
  const double ax = a.x, ay = a.y, bx = b.x, by = b.y;
  const double radius = width * 0.5;
  if (ax - radius >= major || bx + radius <= 0 ||
      std::min(ay, by) - radius >= minor || std::max(ay, by) + radius <= 0) return;
  const double slope = (by - ay) / (bx - ax);
  const double intercept = (ay * bx - by * ax) / (bx - ax);
  const double r2 = square(radius);
  const double band = radius * std::sqrt(1 + square(slope));
  const double half = band + std::abs(slope) * 0.5;
  const auto end = clip(std::ceil(bx + radius), major);
  for (unsigned x = clip(ax - radius, major); x < end; ++x) {
    const double middle = slope * (x + 0.5) + intercept;
    const auto stop = clip(std::ceil(middle + half), minor);
    for (unsigned y = clip(middle - half, minor); y < stop; ++y) {
      unsigned mask = 0;
      for (unsigned i = 0; i < samples.size(); ++i) {
        const double u = x + static_cast<double>(flip ? samples[i].y : samples[i].x);
        const double v = y + static_cast<double>(flip ? samples[i].x : samples[i].y);
        if (std::abs(v - slope * u - intercept) > band) continue;
        if ((u - ax) + slope * (v - ay) < 0 && square(u - ax) + square(v - ay) > r2) continue;
        if ((u - bx) + slope * (v - by) > 0 && square(u - bx) + square(v - by) > r2) continue;
        mask |= 1U << i;
      }
      if (mask) cover(flip ? y : x, flip ? x : y, mask, source);
    }
  }
}

void Batch::dot(Point center, float radius, Color color) {
  const auto source = ink(color);
  if (bitmap.pixels.empty() || !source[3] || !finite(center) ||
      !std::isfinite(radius) || radius <= 0) return;
  const double cx = center.x, cy = center.y;
  if (cx + radius <= 0 || cx - radius >= bitmap.width) return;
  const auto right = clip(std::ceil(cx + radius), bitmap.width);
  const auto bottom = clip(std::ceil(cy + radius), bitmap.height);
  for (unsigned y = clip(cy - radius, bitmap.height); y < bottom; ++y) {
    for (unsigned x = clip(cx - radius, bitmap.width); x < right; ++x) {
      unsigned mask = 0;
      for (unsigned i = 0; i < samples.size(); ++i) {
        if (square(x - cx + samples[i].x) + square(y - cy + samples[i].y) <= square(radius))
          mask |= 1U << i;
      }
      if (mask) cover(x, y, mask, source);
    }
  }
}

void Batch::triangle(Point a, Point b, Point c, Color color) {
  const auto source = ink(color);
  if (bitmap.pixels.empty() || !source[3] || !finite(a) || !finite(b) || !finite(c)) return;
  if (std::max({a.x, b.x, c.x}) <= 0 || std::min({a.x, b.x, c.x}) >= bitmap.width) return;
  const Edge edges[]{{a, b}, {b, c}, {c, a}};
  const auto bottom = clip(std::ceil(std::max({a.y, b.y, c.y})), bitmap.height);
  for (unsigned y = clip(std::min({a.y, b.y, c.y}), bitmap.height); y < bottom; ++y) {
    unsigned left[4]{}, right[4]{};
    unsigned first = bitmap.width, last = 0;
    for (unsigned i = 0; i < samples.size(); ++i) {
      const double row = y + static_cast<double>(samples[i].y);
      unsigned low = bitmap.width, high = 0;
      // Top/left inclusive, bottom/right exclusive. Complementary triangles
      // split the samples of a shared pixel without gaps or double blending.
      for (const auto& edge : edges) {
        if (row < edge.top || row >= edge.bottom) continue;
        const auto x = clip(std::ceil(edge.slope * row + edge.intercept - samples[i].x), bitmap.width);
        low = std::min(low, x);
        high = std::max(high, x);
      }
      left[i] = low;
      right[i] = high;
      first = std::min(first, low);
      last = std::max(last, high);
    }
    for (unsigned x = first; x < last; ++x) {
      unsigned mask = 0;
      for (unsigned i = 0; i < samples.size(); ++i)
        if (x >= left[i] && x < right[i]) mask |= 1U << i;
      if (mask) cover(x, y, mask, source);
    }
  }
}

} // namespace cgpui::raster

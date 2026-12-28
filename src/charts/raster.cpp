#include "chart_internal.hpp"
#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::charts {
namespace {

// A trapezoid spanning zero is two triangles on opposite sides of
// the baseline. Split there first, avoiding overlapping translucent fills.
void area(raster::Batch& batch, Point a, Point b, float base, Color ink) {
  ink.a *= 0.28F;
  if ((a.y < base) != (b.y < base)) {
    const Point cross{std::lerp(a.x, b.x, (base - a.y) / (b.y - a.y)), base};
    batch.triangle(a, cross, {a.x, base}, ink);
    batch.triangle(b, cross, {b.x, base}, ink);
  } else {
    batch.triangle(a, b, {a.x, base}, ink);
    batch.triangle(b, {b.x, base}, {a.x, base}, ink);
  }
}

void draw(raster::Batch& batch, const detail::Trace& t, Scale x, Scale y, float dpi) {
  if (t.market) {
    t.market->draw(batch, t.prices, x, y, dpi, t.color, t.down, t.style == MarketStyle::ohlc);
    return;
  }
  const auto& points = t.geometry.vertices;
  const auto width = static_cast<float>(batch.bitmap.width);
  const auto height = static_cast<float>(batch.bitmap.height);
  const auto vertical = [&](double value) { return height * static_cast<float>(1 - y.unit(value)); };
  const auto base = t.kind == Kind::bars || t.kind == Kind::area ? vertical(0) : 0;
  const auto bar = std::clamp(0.4F * width / static_cast<float>(std::max<std::size_t>(1, t.geometry.visible)),
                              0.5F, std::max(0.5F, dpi * 14));
  Point previous{};
  for (std::size_t i = 0; i < points.size(); ++i) {
    const auto& v = points[i];
    const Point p{width * static_cast<float>(x.unit(v.point.x)), vertical(v.point.y)};
    if (t.kind == Kind::bars) {
      const float left = p.x - bar, right = p.x + bar;
      batch.triangle({left, base}, {right, base}, {left, p.y}, t.color);
      batch.triangle({left, p.y}, {right, base}, {right, p.y}, t.color);
    } else if (t.kind == Kind::scatter) {
      batch.dot(p, 2.6F * dpi, t.color);
    } else if (v.start) {
      if (i + 1 == points.size() || points[i + 1].start)
        batch.dot(p, 2.0F * dpi, t.color);
    } else {
      if (t.kind == Kind::area) area(batch, previous, p, base, t.color);
      batch.line(previous, p, 1.7F * dpi, t.color);
    }
    previous = p;
  }
}

} // namespace

bool Chart::State::rasterize() {
  if (stats.vertices) {
    raster::Batch batch;
    std::swap(batch.bitmap, image.bitmap);
    if (!batch.reset(static_cast<std::uint32_t>(stats.width),
                     static_cast<std::uint32_t>(stats.height))) return false;
    const Scale horizontal(viewport.visible()), vertical(y);
    for (const auto& trace : traces)
      if (trace.enabled) draw(batch, trace, horizontal, vertical, dpi);
    std::swap(batch.bitmap, image.bitmap);
    ++stats.builds;
  } else {
    image.bitmap = {};
  }
  dirty = false;
  pending = true;
  return true;
}

} // namespace cgpui::charts

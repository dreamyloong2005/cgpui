#include "chart_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::charts {
namespace {

void include(std::optional<Range>& range, double y) {
  if (!range) range = Range{y, y};
  else {
    range->low = std::min(range->low, y);
    range->high = std::max(range->high, y);
  }
}

Sample interpolate(Sample a, Sample b, double x) {
  return {x, std::lerp(a.y, b.y, Scale({a.x, b.x}).unit(x))};
}

// Only connected traces have clip neighbours. Limit their y contribution
// to the portion of the segment actually inside the plot.
void clip(std::vector<Vertex>& points, Range view, Kind kind) {
  if (points.empty()) return;
  if (kind == Kind::scatter || kind == Kind::bars) {
    if (points.back().point.x > view.high) points.pop_back();
    if (!points.empty() && points.front().point.x < view.low) points.erase(points.begin());
    return;
  }
  if (points.size() < 2) return;
  const auto first = points.front().point;
  const auto last = points.back().point;
  const auto before_last = points[points.size() - 2].point;
  if (first.x < view.low)
    points.front().point = interpolate(first, points[1].point, view.low);
  if (last.x > view.high)
    points.back().point = interpolate(before_last, last, view.high);
}

} // namespace

bool detail::Trace::refresh(Range x, std::size_t width, Sampling mode) {
  const auto next = source->version();
  const auto length = source->size();
  if (view == x && pixels == width && sampling == mode &&
      ((next == version && count == length) || (right_sealed && length > count))) {
    count = length;
    version = next;
    return false;
  }
  if (market) prices = market->bars(*source, x, width, mode);
  else {
    geometry = source->geometry(x.low, x.high, width, mode);
    clip(geometry.vertices, x, kind);
  }
  count = length;
  version = next;
  pixels = width;
  sampling = mode;
  view = x;
  right_sealed = length && source->at(length - 1).x > x.high;
  return true;
}

void Chart::State::query() {
  std::optional<Range> domain;
  for (const auto& t : traces) {
    if (!t.enabled || !t.source->size()) continue;
    include(domain, t.source->at(0).x);
    include(domain, t.source->at(t.source->size() - 1).x);
  }
  if (domain) viewport.set_domain(*domain);

  stats.visible = stats.inspected = stats.vertices = 0;
  for (auto& t : traces) {
    if (!t.enabled) continue;
    if (t.refresh(viewport.visible(), stats.width, sampling)) {
      ++stats.queries;
      dirty = true;
    }
    stats.visible += t.market ? t.prices.visible : t.geometry.visible;
    stats.inspected += t.market ? t.prices.inspected : t.geometry.inspected;
    stats.vertices += t.market ? t.prices.bars.size() : t.geometry.vertices.size();
  }
  if (!dirty) return;
  std::optional<Range> extent;
  for (const auto& t : traces) {
    if (!t.enabled) continue;
    for (const auto& bar : t.prices.bars) {
      include(extent, bar.candle.low);
      include(extent, bar.candle.high);
    }
    if (t.geometry.vertices.empty()) continue;
    if (t.kind == Kind::bars || t.kind == Kind::area) include(extent, 0);
    for (const auto& v : t.geometry.vertices) include(extent, v.point.y);
  }
  if (!extent) y = {};
  else {
    const Scale vertical(*extent);
    y = {vertical.value(-0.06), vertical.value(1.06)};
  }
}

} // namespace cgpui::charts

#include "chart_internal.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace cgpui::charts {
namespace {
using detail::Trace;
using Index = std::optional<std::size_t>;

bool visible(const Trace& trace, std::size_t index) {
  if (index >= trace.count) return false;
  // Projection can interpolate clip neighbours onto the edge of the plot.
  // Their raw x values, not the displayed coordinates, decide eligibility.
  const auto p = trace.source->at(index);
  return trace.view.low <= p.x && p.x <= trace.view.high && std::isfinite(p.y);
}

Index adjacent(const Trace& trace, std::size_t from, bool forward) {
  if (forward ? from + 1 >= trace.count : from == 0) return {};
  const auto next = forward ? from + 1 : from - 1;
  if (visible(trace, next)) return next;

  // The immediate raw neighbour is missing or outside the view. Every
  // finite run keeps its first and last index, even in extrema mode.
  // Jump the gap without scanning missing samples or querying geometry.
  std::size_t index;
  if (trace.market) {
    const auto& bars = trace.prices.bars;
    const auto it = std::ranges::lower_bound(bars, next, {}, &MarketBar::first);
    if (forward ? it == bars.end() : it == bars.begin()) return {};
    index = forward ? it->first : std::prev(it)->last;
  } else {
    const auto& vertices = trace.geometry.vertices;
    const auto it = std::ranges::lower_bound(vertices, next, {}, &Vertex::index);
    if (forward ? it == vertices.end() : it == vertices.begin()) return {};
    index = forward ? it->index : std::prev(it)->index;
  }
  if (!visible(trace, index)) return {};
  return index;
}

Index closest(const Trace& trace, double x) {
  const auto nearest = trace.source->nearest(x);
  if (!nearest) return {};
  // A new batch may have been appended since layout.
  const auto index = std::min(*nearest, trace.count - 1);
  if (visible(trace, index)) return index;
  const auto left = adjacent(trace, index, false);
  const auto right = adjacent(trace, index, true);
  if (!left) return right;
  if (!right) return left;
  return x - trace.source->at(*left).x <= trace.source->at(*right).x - x ? left : right;
}
} // namespace

bool Chart::State::step_pick(unsigned key_code) {
  if (key_code < 37 || key_code > 40 || !ready || compact || drag || traces.empty()) return false;
  const auto view = viewport.visible();
  const auto eligible = [&](std::size_t series) {
    const auto& t = traces[series];
    return t.enabled && t.pixels && t.view == view && t.count && t.source->size() >= t.count;
  };
  const auto select = [&](std::size_t series, std::size_t index) {
    const auto& trace = traces[series];
    hover = Hover{series, index, trace.source->at(index), {}};
    if (trace.market) hover->candle = trace.market->candle(*trace.source, index);
    pointer.reset();
    keyboard_pick = true;
    return true;
  };

  const auto count = traces.size();
  const bool current = hover && hover->series < count && eligible(hover->series) &&
                       visible(traces[hover->series], hover->index);
  if (current && (key_code == 37 || key_code == 39)) {
    const auto next = adjacent(traces[hover->series], hover->index, key_code == 39);
    return select(hover->series, next.value_or(hover->index));
  }

  // Vertical movement wraps across enabled traces, including the original
  // trace if it is the only selectable one. Horizontal movement never wraps.
  const bool reverse = key_code == 38;
  const double x = current ? hover->point.x : (key_code == 37 ? view.high : view.low);
  auto series = current ? hover->series : (reverse ? 0 : count - 1);
  for (std::size_t i = 0; i < count; ++i) {
    series = (series + (reverse ? count - 1 : 1)) % count;
    if (!eligible(series)) continue;
    if (const auto index = closest(traces[series], x)) return select(series, *index);
  }
  return false;
}

} // namespace cgpui::charts

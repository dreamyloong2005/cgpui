#include "chart_internal.hpp"

#include <cmath>
#include <limits>

namespace cgpui::charts {

void Chart::clear_keyboard_pick() {
  if (state_->keyboard_pick) state_->clear_pick();
}

void Chart::State::clear_pick() {
  keyboard_pick = false;
  pointer.reset();
  hover.reset();
}

void Chart::State::pick() {
  if (keyboard_pick && hover && !pointer && !drag && !compact) {
    // Keep the original sample through relayout and live appends, not a
    // pixel that may now fall on a different sample or a missing value.
    const auto& trace = traces[hover->series];
    const auto view = viewport.visible();
    if (trace.enabled && hover->index < trace.count &&
        view.low <= hover->point.x && hover->point.x <= view.high &&
        trace.source->at(hover->index) == hover->point) return;
  }
  keyboard_pick = false;
  hover.reset();
  if (drag || !pointer || !contains(plot, *pointer)) return;
  const auto x = Scale(viewport.visible());
  const auto at = x.value((static_cast<double>(pointer->x) - plot.origin.x) / plot.size.width);
  const Scale vertical(y);
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto& trace = traces[i];
    if (!trace.enabled) continue;
    const auto index = trace.source->nearest(at);
    if (!index) continue;
    const auto p = trace.source->at(*index);
    if (!std::isfinite(p.y) || p.x < x.domain().low || p.x > x.domain().high) continue;
    const auto dx = x.unit(p.x) * plot.size.width + plot.origin.x - pointer->x;
    const auto dy = (1 - vertical.unit(p.y)) * plot.size.height + plot.origin.y - pointer->y;
    const auto distance = dx * dx + dy * dy;
    if (distance < best) {
      best = distance;
      hover = Hover{i, *index, p, {}};
      if (trace.market) hover->candle = trace.market->candle(*trace.source, *index);
    }
  }
}

} // namespace cgpui::charts

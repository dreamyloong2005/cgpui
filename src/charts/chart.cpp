#include "chart_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::charts {

Chart::Chart(ImageAssetId id) : state_(std::make_shared<State>()) { state_->image.id = id; }
Chart::~Chart() = default;

bool Chart::add(const SeriesSource& source, std::string name, Color color, Kind kind, bool enabled) {
  auto& s = *state_;
  if (name.empty() || s.traces.size() >= 4) return false;
  s.traces.push_back({&source, std::move(name), color, kind, enabled});
  return true;
}

bool Chart::State::toggle(std::size_t index) {
  if (index >= traces.size()) return false;
  traces[index].enabled = !traces[index].enabled;
  if (keyboard_pick && hover && hover->series == index) clear_pick();
  dirty = true;
  return true;
}

bool Chart::toggle(std::size_t i) { return state_->toggle(i); }

bool Chart::enabled(std::size_t i) const {
  return i < state_->traces.size() && state_->traces[i].enabled;
}

bool Chart::set_kind(std::size_t i, Kind kind) {
  if (i >= state_->traces.size()) return false;
  auto& t = state_->traces[i];
  if (t.market || t.kind == kind) return false;
  const auto connected = [](Kind k) { return k == Kind::line || k == Kind::area; };
  if (connected(t.kind) != connected(kind)) t.pixels = 0; // Different edge clipping.
  t.kind = kind;
  if (t.enabled) state_->dirty = true;
  return true;
}

void Chart::set_sampling(Sampling sampling) { state_->sampling = sampling; }
void Chart::set_overview(bool compact) { state_->compact = compact; }
void Chart::set_selection(std::optional<Range> range) {
  if (range && (!std::isfinite(range->low) || !std::isfinite(range->high) ||
                range->low >= range->high)) range.reset();
  state_->selection = range;
}
std::optional<Range> Chart::selection() const { return state_->selection; }
Viewport& Chart::viewport() { return state_->viewport; }
const Viewport& Chart::viewport() const { return state_->viewport; }
Range Chart::y_range() const { return state_->y; }
Rect Chart::plot() const { return state_->ready ? state_->plot : Rect{}; }
std::optional<Hover> Chart::hover() const { return state_->hover; }
Metrics Chart::metrics() const { return state_->stats; }
void Chart::request_upload() { state_->pending = true; }

bool Chart::layout(Rect bounds, DpiScale scale) {
  auto& s = *state_;
  const auto [x, y] = bounds.origin;
  const auto [w, h] = bounds.size;
  const auto plot = s.compact ? bounds : Rect{{x + 76, y + 44}, {w - 96, h - 80}};
  const auto width = std::ceil(static_cast<double>(plot.size.width) * scale.value);
  const auto height = std::ceil(static_cast<double>(plot.size.height) * scale.value);
  if (!s.image.id.value || !std::isfinite(x + w) || !std::isfinite(y + h) ||
      (s.compact ? w < 32 || h < 16 : w < 340 || h < 200) ||
      !(width > 0 && width <= 8192 && height > 0 && height <= 8192) ||
      width * height > 8 * 1024 * 1024) {
    // The renderer may evict an image while the plot is suppressed.
    // Even the same extent must requeue it when the plot returns.
    if (s.ready && s.stats.vertices) s.pending = true;
    s.ready = false;
    s.clear_pick();
    return false;
  }

  s.bounds = bounds;
  s.plot = plot;
  const auto legend = std::min(164.0F, (w - 32) / static_cast<float>(std::max<std::size_t>(1, s.traces.size())));
  float left = x + 16;
  for (auto& trace : s.traces) {
    trace.legend = {{left, y + 7}, {legend - 4, 28}};
    left += legend;
  }
  if (s.stats.width != width || s.stats.height != height || s.dpi != scale.value)
    s.dirty = true;
  s.stats.width = static_cast<std::size_t>(width);
  s.stats.height = static_cast<std::size_t>(height);
  s.dpi = scale.value;
  s.image.logical_size = s.plot.size;
  s.query();
  if (s.dirty && !s.rasterize()) return s.ready = false;
  s.ready = true;
  s.pick();
  return true;
}

} // namespace cgpui::charts

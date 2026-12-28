#include "chart_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::charts {

void Chart::State::axes(PaintList& list, const WorkbenchTheme& t) const {
  const auto [px, py] = plot.origin;
  const auto [w, h] = plot.size;
  const Scale horizontal(viewport.visible()), vertical(y);
  const auto xs = horizontal.ticks(static_cast<std::size_t>(w / 106) + 1);
  const auto ys = vertical.ticks(static_cast<std::size_t>(h / 50) + 1);
  for (double tick : xs) {
    const auto at = px + w * static_cast<float>(horizontal.unit(tick));
    list.fill_rect({{at, py}, {1, h}}, t.divider);
    const auto x = std::min(at - 18, px + w - 57);
    list.fill_text({{x, py + h + 8}, {76, 20}}, t.text_muted,
                   tick_label(tick, xs[1] - xs[0]), t.font, 11);
  }
  for (double tick : ys) {
    const auto at = py + h * static_cast<float>(1 - vertical.unit(tick));
    list.fill_rect({{px, at}, {w, 1}}, tick == 0 ? t.border : t.divider);
    list.fill_text({{px - 61, at - 8}, {60, 19}}, t.text_muted,
                   tick_label(tick, ys[1] - ys[0]), t.font, 11);
  }
}

void Chart::State::tooltip(PaintList& list, const WorkbenchTheme& t) const {
  if (!hover) return;
  const auto& trace = traces[hover->series];
  const auto [x, value] = hover->point;
  const auto [px, py] = plot.origin;
  const auto [w, h] = plot.size;
  const auto cx = px + w * static_cast<float>(Scale(viewport.visible()).unit(x));
  const auto cy = py + h * static_cast<float>(1 - Scale(y).unit(value));
  auto line = t.text_muted;
  line.a *= 0.55F;
  list.fill_rect({{cx, py}, {1, h}}, line);
  list.fill_rect({{px, cy}, {w, 1}}, line);
  list.fill_stroked_rounded_rect({{cx - 4, cy - 4}, {8, 8}}, trace.color,
                                BorderRadii::all(4), t.surface, 1.5F);
  const float left = std::clamp(cx + 228 <= px + w ? cx + 14 : cx - 228, px, px + w - 214);
  const float height = hover->candle ? 98.0F : 75.0F;
  const float top = std::clamp(cy - 42, py, py + h - height);
  list.fill_stroked_rounded_rect({{left, top}, {214, height}}, t.tooltip, BorderRadii::all(7), t.border, 1);
  const auto row = [&](float offset, const std::string& label) {
    list.fill_text({{left + 12, top + offset}, {192, 19}}, t.tooltip_text, label, t.font, 12);
  };
  detail::paint_label(list, {{left + 12, top + 7}, {192, 19}}, t.tooltip_text,
                      t.font, 12, trace.name, hover->index);
  row(28, "x    " + tick_label(x, 0));
  if (hover->candle) {
    const auto& c = *hover->candle;
    row(48, "O " + tick_label(c.open, 1) + "    H " + tick_label(c.high, 1));
    row(68, "L " + tick_label(c.low, 1) + "    C " + tick_label(c.close, 1));
  } else row(48, "y    " + tick_label(value, 0));
}

void Chart::paint(PaintList& list, const WorkbenchTheme& t) {
  auto& s = *state_;
  if (!s.ready) return;
  list.push_clip(s.bounds);
  list.fill_stroked_rounded_rect(s.bounds, t.surface, BorderRadii::all(10), t.border, 1);
  if (!s.compact) for (const auto& trace : s.traces) {
    const auto [x, y] = trace.legend.origin;
    const auto w = trace.legend.size.width;
    const auto color = trace.enabled ? trace.color : t.text_disabled;
    list.fill_rounded_rect({{x + 5, y + 12}, {17, 4}}, color, BorderRadii::all(2));
    detail::paint_label(list, {{x + 29, y + 4}, {w - 30, 21}}, trace.enabled ? t.text : t.text_disabled,
                        t.font, 13, trace.name);
    if (!trace.enabled) list.fill_rect({{x + 29, y + 14}, {std::min(w - 30, 60.0F), 1}}, color);
  }
  if (!s.compact) s.axes(list, t);
  const auto* packed = s.packer && s.stats.vertices
      ? s.packer->prepare(s.image, s.stats.builds, s.plot, s.dpi) : nullptr;
  // A fractional move can change whether all adjacent quads can share
  // exact device-space edges without requiring another rasterization.
  if (s.using_atlas != (packed != nullptr)) {
    s.using_atlas = packed != nullptr;
    s.pending = true;
  }
  if (std::exchange(s.pending, false)) {
    list.invalidate_image(s.image.id);
    if (s.stats.vertices) {
      const auto& asset = packed ? *packed : s.image;
      list.upload_image(asset);
      ++s.stats.uploads;
      s.stats.bytes += asset.bitmap.pixels.size();
    }
  }
  list.push_clip(s.plot);
  if (s.stats.vertices) {
    if (packed) s.packer->draw(list);
    else list.draw_image(s.plot, describe_image_asset(s.image));
    if (s.selection) {
      const Scale x(s.viewport.visible());
      const auto position = [&](double v) {
        return s.plot.origin.x + s.plot.size.width * static_cast<float>(std::clamp(x.unit(v), 0.0, 1.0));
      };
      const auto a = position(s.selection->low), b = position(s.selection->high);
      auto wash = t.accent;
      wash.a = 0.16F;
      if (a < b) list.fill_stroked_rounded_rect({{a, s.plot.origin.y}, {b - a, s.plot.size.height}},
                                                wash, BorderRadii::all(2), t.accent, 1);
    }
    if (!s.compact) s.tooltip(list, t);
  } else {
    const auto [x, y] = s.plot.origin;
    const auto [w, h] = s.plot.size;
    list.fill_text({{x + w / 2 - 62, y + h / 2 - 10}, {140, 24}}, t.text_muted,
                   "No visible data", t.font, 14);
  }
  list.pop_clip();
  if (s.compact && s.brush_focused)
    list.stroke_rounded_rect(s.bounds, t.focus_ring, BorderRadii::all(4), t.focus_ring_width);
  list.pop_clip();
}

} // namespace cgpui::charts

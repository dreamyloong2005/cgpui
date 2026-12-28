#include "progress.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <string>
#include <utility>

namespace lab {
using namespace cgpui;

void Progress::set_effect(EffectHandle program, bool required) {
  effect_ = std::move(program);
  require_effect_ = required;
}

void Progress::paint(PaintList& list, Size viewport) {
  const float x = viewport.width / 2;
  const float y = viewport.height / 2;
  const Color ink = rgb(237, 242, 255);
  const Color accent = rgb(102, 217, 196);
  const Color muted = rgb(157, 175, 204);
  list.fill_rect({{}, viewport}, surface_);
  list.fill_text({{x - 100, y - 88}, {140, 24}}, ink, "Progress", {}, 18);
  list.fill_text({{x + 49, y - 88}, {60, 24}}, accent, std::to_string(percent_) + "%", {}, 18);
  list.fill_rounded_rect({{x - 100, y - 46}, {200, 64}}, rgb(32, 42, 62), BorderRadii::all(10));
  // M0 reference: exact 100 x 20 rectangle, independent of the slider track.
  const auto bar_start = list.commands().size();
  if (effect_ || require_effect_) {
    ShaderParams params;
    params.v[0][0] = percent_ / 100.f;
    const auto [fill, track] = colors_;
    params.v[1] = {fill.r, fill.g, fill.b, fill.a};
    params.v[2] = {track.r, track.g, track.b, track.a};
    list.draw_effect(bar_, effect_, params, {1, 0, 1, 1});
  } else {
    list.fill_rect(bar_, colors_.track);
    if (percent_ > 0)
      list.fill_rect({bar_.origin, {static_cast<float>(percent_), 20}}, colors_.fill);
  }
  FrameObserver::mark_paint(list, bar_id_, bar_start,
      !effect_ && require_effect_ ? PaintOrigin::unknown : PaintOrigin::parameter);
  if (slider_id_.value) paint_slider(list);
  if (number_id_.value) {
    const auto begin = list.commands().size();
    list.fill_rounded_rect(number_, editing_ ? accent : muted, BorderRadii::all(5));
    const Rect text{{number_.origin.x + 6, number_.origin.y + 2}, {number_.size.width - 6, 20}};
    if (text.size.width > 0) {
      list.fill_text(text, rgb(20, 26, 40), editing_ ? number_text_ + "|" : number_text_, {}, 15);
      if (composing_) list.fill_rect({{text.origin.x, text.origin.y + 18}, {text.size.width, 1}}, ink);
    }
    FrameObserver::mark_paint(list, number_id_, begin, gap_origin_);
  }
  if (layout_.show_hint && (number_id_.value || slider_id_.value)) {
    const float bottom = controls_.origin.y + controls_.size.height;
    const float hint = bottom + (layout_.grouped ? 4 : 15);
    if (!layout_.grouped || hint + 20 <= viewport.height)
      list.fill_text({{x - 100, hint}, {218, 20}}, muted,
                     number_id_.value ? "0-100: Enter / Esc" : "Drag or use Left / Right", {}, 13);
  }
}

void Progress::paint_slider(PaintList& list) const {
  const float start = track_.origin.x;
  const float width = track_.size.width;
  const float filled = width * percent_ / 100;
  const Color ink = rgb(237, 242, 255);
  const Color accent = rgb(102, 217, 196);
  const auto slider_start = list.commands().size();
  const float center = track_.origin.y + 12;
  list.fill_rounded_rect({{start, center - 2}, {width, 4}}, rgb(62, 77, 99), BorderRadii::all(2));
  if (filled > 0) list.fill_rect({{start, center - 2}, {filled, 4}}, accent);
  if (focused_) {
    list.fill_rounded_rect({{start + filled - 10, center - 10}, {20, 20}},
                           accent, BorderRadii::all(10));
  }
  list.fill_rounded_rect({{start + filled - 7, center - 7}, {14, 14}}, ink, BorderRadii::all(7));
  FrameObserver::mark_paint(list, slider_id_, slider_start, gap_origin_);
}
} // namespace lab

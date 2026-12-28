#include "player_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::media {

void Player::State::draw_video(PaintList& list) {
  if (std::exchange(pending, false)) {
    const auto& f = snapshot.format;
    const auto& frame = snapshot.frame;
    auto& bitmap = image.bitmap;
    if (frame || !bitmap.pixels.empty()) list.invalidate_image(image.id);
    if (frame && f.width && f.height && f.width <= 8192 && f.height <= 8192 &&
        frame->rgba.size() == f.width * f.height * 4 && snapshot.phase != Phase::failed) {
      bitmap.width = f.width;
      bitmap.height = f.height;
      bitmap.stride = f.width * 4;
      bitmap.pixels = frame->rgba;
      image.logical_size = {static_cast<float>(f.width), static_cast<float>(f.height)};
      list.upload_image(image);
      ++uploads;
    } else bitmap = {};
  }
  if (!image.bitmap.pixels.empty()) list.draw_image(video, describe_image_asset(image));
}

void Player::State::draw_waveform(PaintList& list, Rect area, const WorkbenchTheme& t) const {
  const auto& peaks = snapshot.waveform;
  if (peaks.empty()) return;
  const auto [x, y] = area.origin;
  const auto [w, h] = area.size;
  const auto dx = w / static_cast<float>(peaks.size());
  const auto progress = static_cast<double>(position().count()) /
      std::max<Time::rep>(snapshot.format.duration.count(), 1);
  // A signed square root keeps quiet accents legible on the short seek strip.
  const auto ordinate = [=](float v) {
    return y + h * (0.5F - std::copysign(std::sqrt(std::abs(v) / 32768.0F), v) * 0.5F);
  };
  for (std::size_t i = 0; i < peaks.size(); ++i) {
    const auto [lo, hi] = peaks[i];
    const auto top = ordinate(hi);
    const auto color = i < progress * peaks.size() ? t.accent : t.text_muted;
    list.fill_rect({{x + i * dx, top}, {std::max(1.0F, dx - 1), std::max(1.0F, ordinate(lo) - top)}}, color);
  }
}

void Player::paint(PaintList& list, const WorkbenchTheme& t) {
  auto& s = *state_;
  if (!s.ready) return;
  using Control = State::Control;
  const auto& p = s.snapshot;
  const auto [x, y] = s.bounds.origin;
  const auto [w, h] = s.bounds.size;
  list.push_clip(s.bounds);
  list.fill_rounded_rect(s.bounds, t.surface, BorderRadii::all(10));
  list.fill_rect(s.stage, !p.format.width ? t.surface : s.immersive ? rgb(0, 0, 0) : rgb(13, 21, 34));
  s.draw_video(list);
  if (!p.format.width && p.format.channels && !p.error) {
    const float cy = y + s.stage.size.height / 2;
    s.draw_waveform(list, {{x + 20, cy - s.stage.size.height * 0.35F},
                           {w - 40, s.stage.size.height * 0.7F}}, t);
    const auto label = std::to_string(p.format.sample_rate) + " Hz    /    " +
        (p.format.channels == 1 ? "Mono" : "Stereo");
    list.fill_text({{x + 18, y + 12}, {200, 22}}, t.text_muted, label, t.font, 13);
  } else if (s.image.bitmap.pixels.empty()) {
    const float cy = y + s.stage.size.height / 2;
    list.fill_rounded_rect({{x + w / 2 - 104, cy - 18}, {208, 36}}, t.tooltip, BorderRadii::all(8));
    list.fill_text({{x + w / 2 - 80, cy - 10}, {170, 23}}, t.tooltip_text, state_label(), t.font, 15);
  }

  if (const auto text = subtitle(); !text.empty()) s.draw_subtitle(list, t, text);
  if (!s.controls_visible()) {
    list.pop_clip();
    return;
  }
  if (s.immersive && p.format.width) {
    const auto top = s.seek.origin.y - 8;
    list.fill_rect({{x, top}, {w, y + h - top}}, t.surface);
  }
  const auto track = [&](Rect box, float ratio, bool enabled) {
    const auto at = box.origin.x + ratio * box.size.width;
    const auto cy = box.origin.y + box.size.height / 2;
    list.fill_rect({{box.origin.x, cy - 1.5F}, {box.size.width, 3}}, t.divider);
    if (!enabled) return;
    if (ratio > 0) list.fill_rect({{box.origin.x, cy - 1.5F}, {ratio * box.size.width, 3}}, t.accent);
    list.fill_stroked_rounded_rect({{at - 6, cy - 6}, {12, 12}}, t.accent, BorderRadii::all(6), t.surface, 1);
  };
  if (p.format.width) s.draw_waveform(list, s.seek, t);
  const auto progress = static_cast<float>(s.position().count()) /
      std::max<Time::rep>(p.format.duration.count(), 1);
  track(s.seek, std::clamp(progress, 0.0F, 1.0F), s.enabled(Control::seek));
  const bool sound = s.enabled(Control::volume);
  track(s.volume, p.volume, sound);
  const auto volume = std::to_string(std::lround(p.volume * 100)) + "%";
  list.fill_text({{x + w - 42, y + h - 39}, {42, 20}}, sound ? t.text : t.text_disabled, volume, t.font, 12);

  const auto button = [&](Rect box, std::string_view label, bool enabled, bool active) {
    const auto [left, top] = box.origin;
    const auto color = !enabled ? t.text_disabled : active ? t.accent_text : t.text;
    list.fill_rounded_rect(box, enabled && active ? t.accent : t.surface_alt, BorderRadii::all(6));
    list.fill_text({{left + 12, top + 6}, {box.size.width - 16, 22}}, color, label, t.font, 13);
  };
  button(s.play, s.primary_label(false), s.enabled(s.primary()), true);
  button(s.mute, s.mute_label(), sound, p.muted);
  button(s.speed, s.speed_label(), s.enabled(Control::speed), p.rate != 1);
  if (s.track) button(s.captions, "CC", s.enabled(Control::captions), s.show_captions);
  list.fill_text({{x + 104, s.play.origin.y + 6}, {s.captions.origin.x - x - 110, 22}},
                 preview() ? t.accent : t.text, s.timestamp(), t.font, 13);
  list.pop_clip();
}

} // namespace cgpui::media

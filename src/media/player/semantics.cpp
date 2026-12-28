#include "player_internal.hpp"

#include <cmath>
#include <utility>

namespace cgpui::media {

void Player::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent, bool focus) {
  using Control = State::Control;
  auto& s = *state_;
  if (!s.ready) return;
  const auto& p = s.snapshot;
  const auto root = builder.add(parent, WidgetNode{
      .name = "Media player", .value = state_label() + ", " + s.timestamp(),
      .bounds = s.bounds, .focusable = true, .hit_testable = true}, true, &s.element);
  if (focus) builder.request_focus(&s.element);
  const auto add = [&](Control control, Rect rect, std::string name, std::string value,
                       std::optional<AccessibilityRangeValue> range = {}) {
    WidgetNode node{.role = range ? AccessibilityRole::slider : AccessibilityRole::button,
        .name = std::move(name), .value = std::move(value), .patterns = {.invokable = !range, .range = range},
        .bounds = rect, .hit_testable = true, .enabled = s.enabled(control),
        .cursor = range ? CursorShape::resize_left_right : CursorShape::pointing_hand};
    if (!node.enabled) node.cursor.reset();
    node.on_action = [weak = std::weak_ptr<State>(state_), generation = p.generation, control, range]
        (const AccessibilityActionRequested& e) {
      const auto state = weak.lock();
      if (!state || !state->enabled(control) || state->drag || state->snapshot.generation != generation)
        return EventResult::unhandled();
      if (control != Control::reveal && !state->controls_visible()) return EventResult::unhandled();
      if (range) {
        const double value = e.numeric_value;
        if (e.kind != AccessibilityActionKind::set_range_value || !std::isfinite(value) ||
            value < range->minimum || value > range->maximum || state->session.status().generation != generation)
          return EventResult::unhandled();
        if (control == Control::volume) state->session.set_volume(static_cast<float>(value / 100));
        else if (!state->session.seek(Time(std::llround(value * 1'000'000)))) return EventResult::unhandled();
      } else if (e.kind != AccessibilityActionKind::invoke || !state->activate(control))
        return EventResult::unhandled();
      return EventResult::consumed_event();
    };
    builder.add(root, std::move(node));
  };
  if (const auto text = subtitle(); !text.empty())
    builder.add(root, WidgetNode{.role = AccessibilityRole::text, .name = "Subtitle",
        .value = std::string(text), .bounds = s.subtitle_area});
  if (!s.controls_visible()) {
    add(Control::reveal, s.stage, "Show controls", {});
    return;
  }
  add(s.primary(), s.play, s.primary_label(true), {});
  add(Control::seek, s.seek, "Seek", s.timestamp(),
      AccessibilityRangeValue{s.position().count() / 1e6, 0, p.format.duration.count() / 1e6, 1, 10});
  add(Control::mute, s.mute, s.mute_label(), {});
  add(Control::volume, s.volume, "Volume", std::to_string(std::lround(p.volume * 100)) + "%",
      AccessibilityRangeValue{p.volume * 100.0, 0, 100, 5, 10});
  add(Control::speed, s.speed, "Playback speed", s.speed_label());
  if (s.track) add(Control::captions, s.captions, s.show_captions ? "Hide subtitles" : "Show subtitles", {});
}

} // namespace cgpui::media

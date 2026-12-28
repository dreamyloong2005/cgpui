#include "player_internal.hpp"
#include "cgpui/media/subtitles.hpp"
#include "cgpui/ui/text_measurement.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::media {

bool Player::set_subtitles(std::shared_ptr<const Subtitles> track) {
  auto& s = *state_;
  const auto current = s.session.status();
  if (track && (!track->size() || !current.source || current.error)) return false;
  s.track_source = track ? current.source : 0;
  s.show_captions = static_cast<bool>(track);
  s.track = std::move(track);
  return true;
}

std::string_view Player::subtitle() const {
  const auto& s = *state_;
  const auto& p = s.snapshot;
  // A seek drag previews the timestamp only. Never put a future cue over
  // the old picture, or show one while the decoder is still seeking.
  if (!s.show_captions || !s.enabled(State::Control::captions) ||
      (p.phase != Phase::paused && p.phase != Phase::playing)) return {};
  return s.track->at(p.position);
}

void Player::State::draw_subtitle(PaintList& list, const WorkbenchTheme& theme,
                                  std::string_view text) const {
  const auto [x, y] = subtitle_area.origin;
  const auto width = subtitle_area.size.width;
  const auto split = text.find('\n');
  const auto line = [&](std::string_view content, float top) {
    constexpr float size = 17;
    const auto measure = [&](std::string_view value) {
      return measure_text(value, theme.font, size, list.scale());
    };
    const auto metrics = measure(content);
    const float limit = width - 24;
    auto advance = metrics.logical_size.width;
    std::string shortened;
    if (advance > limit) {
      const auto room = limit - measure("…").logical_size.width;
      float used = 0;
      std::size_t end = 0;
      for (const auto& column : metrics.grapheme_columns) {
        used += column.advance;
        if (used > room) break;
        end = column.byte_end;
      }
      shortened.assign(content.substr(0, end));
      shortened += "…";
      content = shortened;
      advance = std::min(limit, measure(content).logical_size.width);
    }
    const auto left = x + (width - advance) / 2;
    list.fill_rounded_rect({{left - 10, top}, {advance + 20, 30}}, {0, 0, 0, 0.85F}, BorderRadii::all(5));
    list.push_clip({{x, top}, {width, 30}});
    list.fill_text({{left, top + 3}, {advance + 2, 24}}, rgb(255, 255, 255), content, theme.font, size);
    list.pop_clip();
  };
  if (split != text.npos) {
    line(text.substr(0, split), y);
    text.remove_prefix(split + 1);
  }
  line(text, y + 32);
}

} // namespace cgpui::media

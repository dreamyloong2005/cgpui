#pragma once

#include "../media_mjpeg/sync_picture.hpp"
#include "cgpui/media/session.hpp"

namespace lab::media::probe {

enum class Track { sound, dib, mjpeg };

// Check the image against the media timestamp, never against the most recent
// clock poll: the clock can be partway through a picture or skip pictures.
inline bool check_picture(Track track, const cgpui::media::Playback& p, cgpui::media::Time trim = {}) {
  using namespace std::chrono_literals;
  if (!p.frame || p.frame->duration != 40ms - trim ||
      p.frame->pts < 0us || p.frame->pts >= 6s || p.frame->pts % 40ms != trim) return false;
  const auto n = static_cast<int>(p.frame->pts / 40ms);
  if (track == Track::mjpeg)
    return p.format.width == 128 && p.format.height == 80 && mjpeg_sync::picture(*p.frame, n);
  if (track != Track::dib || p.format.width != 320 || p.format.height != 180 ||
      p.frame->rgba.size() != 320 * 180 * 4) return false;
  const auto edge = 16 + 288 * (n + 1) / 150;
  const auto* bar = p.frame->rgba.data() + 4 * (157 * 320 + edge);
  return bar[-4] != 41 && (n == 149 || bar[0] == 41) &&
         p.frame->rgba[4 * (116 * 320 + 280)] == (n % 25 ? 41 : 255);
}

} // namespace lab::media::probe

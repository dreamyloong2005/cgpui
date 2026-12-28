#pragma once

#include "cgpui/media/http_mjpeg.hpp"
#include "../media/session_output_fixture.hpp"
#include "../media_mjpeg/sync_picture.hpp"

#include <algorithm>

namespace mjpeg_session {
using namespace cgpui::media;
using namespace std::chrono_literals;
namespace fake = session_output_fixture;

// Only the loopback test calls this. Both aliases identify one frozen
// version; the worker never consults a mutable "current" grant.
inline bool exercise(const auto& authorize) {
  std::stop_source retired, renewed;
  fake::Probe probe;
  MediaSession session([&](const auto& path, auto stop) -> Result<std::unique_ptr<Decoder>> {
    ++probe.decoders;
    if (path == "first") return open_http_mjpeg(authorize(retired.get_token()), stop);
    if (path == "second") return open_http_mjpeg(authorize(renewed.get_token()), stop);
    return std::unexpected(Error::unavailable);
  }, fake::factory(probe));
  Playback p;
  const auto wait = [&](Phase phase, Time at) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
      p = session.status();
      if (p.phase == phase && p.position == at && !p.play_pending) return true;
      if (p.error) return false;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };
  constexpr auto target = 1s + 2230us;
  session.set_muted(true);
  CHECK(session.open_at("first", target) && wait(Phase::paused, target));
  CHECK(p.frame && p.frame->pts == target && mjpeg_sync::picture(*p.frame, 25));
  CHECK(p.format.channels == 2 && p.format.sample_rate == 48000 && p.metrics.submitted && !p.metrics.played);
  const auto source = p.source;
  std::weak_ptr<const VideoFrame> picture = p.frame;
  CHECK(session.suspend() && wait(Phase::suspended, target) && picture.expired());
  CHECK(probe.released == 1 && !probe.starts && !p.frame && !p.needs_poll());
  const auto saved = p.position;
  CHECK(retired.request_stop());
  probe.offline = true;
  CHECK(session.resume() && wait(Phase::failed, saved));
  CHECK(p.source == source && p.error == Error::cancelled && !p.output_lost && !session.reopen_output());
  CHECK(probe.attempts == 1 && probe.decoders == 1 && !p.metrics.submitted);
  CHECK(session.open_at("first", saved) && wait(Phase::failed, 0us));
  CHECK(p.source != source && p.error == Error::cancelled && !p.frame && p.waveform.empty());
  CHECK(probe.decoders == 2 && probe.attempts == 1);

  const auto refused = p.source;
  probe.offline = false;
  CHECK(session.open_at("second", saved) && wait(Phase::paused, target));
  CHECK(p.source != source && p.source != refused && !p.wants_play && p.muted && !p.needs_poll());
  CHECK(p.frame && p.frame->pts == target && mjpeg_sync::picture(*p.frame, 25));
  // The waveform combines both channels: the left trough at sample 132
  // is deeper than the right trough at sample 114 in this same bin.
  CHECK(!p.waveform.empty());
  const auto peak = p.waveform[48108 * p.waveform.size() / 288000];
  CHECK(peak.high == 2048 && peak.low == -2048);
  CHECK(std::ranges::none_of(p.waveform.begin(), p.waveform.begin() + p.waveform.size() / 6,
                             [](Peak bin) { return bin.high || bin.low; }));
  CHECK(probe.decoders == 3 && probe.devices == 2 && !probe.starts && !probe.overlap);
  CHECK(session.play());
  probe.consumed = 1920; // 40 ms of stereo sample frames, not 1920 individual samples.
  CHECK(wait(Phase::playing, target + 40ms) && p.metrics.played == 1920 && probe.starts == 1);
  CHECK(p.frame && p.frame->pts == 1040ms && mjpeg_sync::picture(*p.frame, 26));
  CHECK(session.pause() && wait(Phase::paused, target + 40ms));
  CHECK(retired.stop_requested() && !renewed.stop_requested() && probe.gain == 0);
  return true;
}
} // namespace mjpeg_session

#include "stream_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::media::detail {
using namespace std::chrono_literals;

Result<void> Stream::open(const Request& r, const OpenDecoder& decode) {
  if (!decode) return std::unexpected(Error::unavailable);
  if (r.path.empty()) return std::unexpected(Error::io);
  auto fresh = decode(r.path, r.cancel.get_token());
  if (!fresh) return std::unexpected(fresh.error());
  if (!*fresh) return std::unexpected(Error::unavailable);
  if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
  decoder = std::move(*fresh);
  const auto f = decoder->format();
  if (f.duration <= Time{} || f.duration > 24h * 7 || (!f.channels && !f.width) ||
      f.video_start < Time{} || f.video_start >= f.duration || (!f.width && f.video_start != Time{}) ||
      bool(f.sample_rate) != bool(f.channels) || bool(f.width) != bool(f.height) ||
      f.channels > 2 || (f.channels && (f.sample_rate < 8000 || f.sample_rate > 192000)) ||
      f.width > 8192 || f.height > 8192 || f.width * f.height > video_bytes / 4)
    return std::unexpected(Error::unsupported);
  if (r.target > f.duration) return std::unexpected(Error::seek);
  if (r.target != Time{}) {
    // Opening at a saved offset must not prime from zero or open a device
    // for a decoder that cannot reach that offset.
    if (auto ok = decoder->seek(r.target, r.cancel.get_token()); !ok) return ok;
    if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
    view.position = base = r.target;
  }
  view.format = f;
  view.generation = r.generation;
  view.phase = Phase::buffering;
  view.source = r.source;
  view.rate_supported = !f.channels;
  if (f.channels) {
    view.waveform.resize(waveform_bins);
    if (auto ok = connect_output(r); !ok) return ok;
  }
  return {};
}

Result<void> Stream::reposition(const Request& r) {
  discard_buffers();
  const bool reconnect = view.format.channels && (!audio || output_lost || output_epoch != r.output_epoch);
  if (reconnect) {
    // Retire the old endpoint before a blocking seek. A decoder refusal
    // belongs to the source, not to the previous endpoint failure.
    audio.reset();
    output_lost = false;
  } else if (audio) {
    if (auto ok = audio->reset(); !ok) return output_failure(ok.error());
    gain = -1;
  }
  if (auto ok = decoder->seek(r.target, r.cancel.get_token()); !ok) return ok;
  if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
  if (reconnect) {
    if (auto ok = connect_output(r); !ok) return ok;
  }
  view.phase = Phase::buffering;
  view.generation = r.generation;
  view.position = base = r.target;
  return {};
}

Result<void> Stream::tick(const Request& r) {
  if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
  if (view.phase == Phase::ended) return {};
  const float volume = r.muted ? 0 : r.volume;
  if (audio && gain != volume) {
    if (auto ok = audio->gain(volume); !ok) return output_failure(ok.error());
    gain = volume;
  }
  if (auto ok = advance(r.play); !ok) return ok;
  present();
  if (auto ok = fill(r.cancel.get_token()); !ok) return ok;
  if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
  present();
  auto& stats = view.metrics;
  stats.peak_buffers = std::max(stats.peak_buffers, buffers.queued);
  stats.submitted = buffers.submitted;
  stats.played = buffers.played;
  stats.output_starvations = buffers.output_starvations;
  // A forward-rounded audio seek may land after the start of the last
  // whole sample. Only accept an empty tail within one sample of EOS.
  if (eof && audio && base > Time{} && !buffers.submitted && !view.frame && pending.empty() &&
      (view.format.duration - base).count() * view.format.sample_rate < 1'000'000)
    view.position = view.format.duration;
  if (eof && !buffers.queued && view.position >= view.format.duration) {
    if (auto ok = set_running(false); !ok) return ok;
    view.phase = Phase::ended;
    return {};
  }
  if (eof && !buffers.submitted && !view.frame && pending.empty())
    return std::unexpected(Error::corrupt);
  if (!eof && !buffers.queued && (!audio_finished() || (!view.frame && pending.empty()))) {
    view.phase = Phase::buffering;
    return {};
  }
  view.phase = r.play ? Phase::playing : Phase::paused;
  return {};
}

} // namespace cgpui::media::detail

#include "stream_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::media::detail {

Result<void> Stream::set_rate(float multiplier) {
  if (audio) {
    if (auto ok = audio->rate(multiplier); !ok) return output_failure(ok.error());
  }
  applied_rate = multiplier;
  return {};
}

Result<void> Stream::set_running(bool enabled) {
  if (running == enabled) return {};
  if (audio) {
    if (auto ok = audio->running(enabled); !ok) return output_failure(ok.error());
  }
  running = enabled;
  last_tick = Clock::now();
  return {};
}

Result<void> Stream::advance(bool play) {
  const auto now = Clock::now();
  const bool wall_clock = running && (!audio || drained);
  auto position = view.position;
  if (audio) {
    if (!play && running) {
      if (auto ok = audio->running(false); !ok) return output_failure(ok.error());
      running = false;
    }
    auto status = audio->status();
    if (!status) return output_failure(status.error());
    if (status->submitted != buffers.submitted || status->played < buffers.played ||
        status->played > status->submitted || status->queued > output_slots)
      return std::unexpected(Error::decode);
    buffers = *status;
    if (!drained) {
      position = base + Time(buffers.played * 1'000'000 / view.format.sample_rate);
      if (running && !buffers.queued && !audio_finished()) {
        ++view.metrics.underruns;
        if (auto ok = set_running(false); !ok) return ok;
      }
      if (audio_finished() && !buffers.queued) drained = true;
    }
  }
  // Use a monotonic clock for silent video or after a shorter audio
  // track has finished. Never let wall time bypass a stalled audio device.
  if (wall_clock) {
    // Carry fractions of a media microsecond across polls and rate changes.
    fraction += (now - last_tick) * static_cast<double>(applied_rate);
    const auto elapsed = std::chrono::duration_cast<Time>(fraction);
    fraction -= elapsed;
    position += elapsed;
  }
  view.position = std::clamp(position, view.position, view.format.duration);
  if (!play) running = false;
  last_tick = now;
  return {};
}

Result<void> Stream::enqueue(VideoFrame frame) {
  const auto f = view.format;
  if (!f.width || frame.duration <= Time{} || frame.duration > f.duration || frame.pts < Time{} ||
      frame.pts > f.duration || frame.rgba.size() != f.width * f.height * 4 ||
      (last_video && frame.pts < *last_video)) return std::unexpected(Error::corrupt);
  if (frame.rgba.capacity() > video_bytes) return std::unexpected(Error::limit);
  ++view.metrics.decoded_video;
  last_video = frame.pts;
  if (frame.pts + frame.duration <= base) {
    ++view.metrics.dropped_video;
    return {};
  }
  // Keep the nearest frames if heavily skewed interleaving requires
  // scanning beyond the video budget to find the next audio block.
  if (pending.size() >= video_slots || frame.rgba.capacity() > video_bytes - bytes) {
    ++view.metrics.dropped_video;
    return {};
  }
  bytes += frame.rgba.capacity();
  view.metrics.peak_video_bytes = std::max(view.metrics.peak_video_bytes, bytes);
  pending.push_back(std::make_shared<VideoFrame>(std::move(frame)));
  return {};
}

void Stream::present() {
  bool advanced = false;
  while (!pending.empty() && pending.front()->pts <= view.position) {
    if (advanced) ++view.metrics.dropped_video;
    bytes -= pending.front()->rgba.capacity();
    view.frame = std::move(pending.front());
    pending.pop_front();
    advanced = true;
  }
  // A seek into an audio-only tail has no picture. Match that result
  // during playback, but keep the final picture if it reaches media EOS.
  if (audio && view.frame && pending.empty()) {
    const auto end = view.frame->pts + view.frame->duration;
    if (end < view.format.duration && end <= view.position && (eof || decoder->video_finished()))
      view.frame.reset();
  }
}

} // namespace cgpui::media::detail

#include "stream_internal.hpp"

#include <algorithm>

namespace cgpui::media::detail {
namespace {

// Absolute rounding, not repeated truncation of packet durations. Valid
// media are limited to one week, keeping the products in signed 64 bits.
std::int64_t frames(Time time, std::uint32_t rate) {
  return (time.count() * rate + 500'000) / 1'000'000;
}

void collect(Playback& view, const AudioBlock& samples, std::size_t offset) {
  const auto channels = view.format.channels;
  const auto total = std::max<std::int64_t>(1, frames(view.format.duration, view.format.sample_rate));
  const auto first = frames(samples.pts, view.format.sample_rate);
  for (auto i = offset; i < samples.pcm.size(); i += channels) {
    const auto frame = first + i / channels;
    if (frame >= static_cast<std::uint64_t>(total)) break;
    auto& peak = view.waveform[frame * waveform_bins / total];
    for (unsigned channel = 0; channel < channels; ++channel) {
      const auto value = samples.pcm[i + channel];
      peak.low = std::min(peak.low, value);
      peak.high = std::max(peak.high, value);
    }
  }
}

} // namespace

Result<void> Stream::stage(AudioBlock samples) {
  const auto channels = view.format.channels;
  const auto rate = view.format.sample_rate;
  if (!audio || samples.pcm.empty() || samples.pcm.size() % channels ||
      samples.pts < Time{} || samples.pts > view.format.duration)
    return std::unexpected(Error::corrupt);
  if (samples.pcm.capacity() > output_block_bytes / sizeof(std::int16_t))
    return std::unexpected(Error::limit);
  const auto at = frames(samples.pts, rate) - frames(base, rate);
  const auto delta = at - static_cast<std::int64_t>(buffers.submitted);
  // Preserve PTS. Supply explicit silence rather than presenting the next
  // PCM packet early, or accepting an unbounded gap from a corrupt file.
  if (delta > rate * 2LL) return std::unexpected(Error::limit);
  padding = delta > 0 ? static_cast<std::uint64_t>(delta) : 0;
  const auto trim = delta < 0 ? std::min<std::uint64_t>(-delta, samples.pcm.size() / channels) : 0;
  view.metrics.trimmed_frames += trim;
  offset = trim * channels;
  if (offset == samples.pcm.size()) return {};
  collect(view, samples, offset);
  block = std::move(samples);
  return {};
}

Result<bool> Stream::fill_audio_gap() {
  const auto pts = decoder->next_audio_pts();
  if (!pts) return false;
  if (*pts < Time{} || *pts > view.format.duration) return std::unexpected(Error::corrupt);
  const auto rate = view.format.sample_rate;
  const auto gap = frames(*pts, rate) - frames(base, rate) - static_cast<std::int64_t>(buffers.submitted);
  if (gap <= 0) return false;
  if (gap > 2LL * rate) return std::unexpected(Error::limit);
  // Only one packet. Recheck video capacity before each additional one.
  padding = std::min<std::uint64_t>(gap, rate / 25);
  if (auto ok = send(); !ok) return std::unexpected(ok.error());
  return true;
}

Result<void> Stream::send() {
  const auto channels = view.format.channels;
  const auto available = padding ? padding : (block->pcm.size() - offset) / channels;
  const auto count = std::min<std::size_t>(available, view.format.sample_rate / 25);
  std::vector<std::int16_t> pcm(count * channels);
  if (padding) {
    view.metrics.silence_frames += count;
    padding -= count;
  } else {
    std::copy_n(block->pcm.data() + offset, pcm.size(), pcm.data());
    offset += pcm.size();
    if (offset == block->pcm.size()) block.reset();
  }
  if (auto ok = audio->submit(std::move(pcm)); !ok) return output_failure(ok.error());
  buffers.submitted += count;
  ++buffers.queued;
  return {};
}

} // namespace cgpui::media::detail

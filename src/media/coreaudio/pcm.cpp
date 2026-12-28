#include "pcm_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::media::coreaudio {
namespace {
static_assert(std::atomic<std::uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free);
// Every float rate in [0.5, 2] is exactly representable with 24 fractional
// bits. Keep the fractional source frame across callbacks and rate changes.
constexpr std::uint64_t scale = 1ULL << 24;
} // namespace

Result<void> Pcm::configure(Format source, std::uint32_t sink_rate) {
  if (source.channels < 1 || source.channels > 2 || source.sample_rate < 8000 ||
      source.sample_rate > 192000 || sink_rate < 8000 || sink_rate > 384000)
    return std::unexpected(Error::unsupported);
  reset();
  channels_ = source.channels;
  source_rate_ = source.sample_rate;
  denominator_ = scale * sink_rate;
  return {};
}

void Pcm::reset() {
  for (auto& slot : slots_) slot = {};
  retired_ = written_ = submitted_ = reading_ = cursor_ = phase_ = 0;
  published_.store(0, std::memory_order_relaxed);
  played_.store(0, std::memory_order_relaxed);
}

OutputStatus Pcm::status() {
  const auto played = played_.load(std::memory_order_acquire);
  while (retired_ != written_ && slots_[retired_ % output_slots].end <= played)
    slots_[retired_++ % output_slots] = {};
  return {played, submitted_, static_cast<std::size_t>(written_ - retired_), std::nullopt};
}

Result<void> Pcm::submit(std::vector<std::int16_t> samples) try {
  if (!channels_ || samples.empty() || samples.size() % channels_) return std::unexpected(Error::unsupported);
  const auto count = samples.size() / channels_;
  constexpr auto max_samples = output_block_bytes / sizeof(std::int16_t);
  if (samples.size() > max_samples || status().queued == output_slots ||
      count > std::numeric_limits<std::uint64_t>::max() - submitted_)
    return std::unexpected(Error::limit);
  if (samples.capacity() > max_samples) std::vector<std::int16_t>(samples).swap(samples);
  slots_[written_ % output_slots] = {std::move(samples), submitted_, submitted_ + count};
  submitted_ += count;
  published_.store(++written_, std::memory_order_release);
  return {};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

Result<void> Pcm::gain(float volume) {
  if (!std::isfinite(volume) || volume < 0 || volume > 1) return std::unexpected(Error::unsupported);
  volume_.store(volume, std::memory_order_relaxed);
  return {};
}

Result<void> Pcm::rate(float multiplier) {
  if (!std::isfinite(multiplier) || multiplier < min_playback_rate || multiplier > max_playback_rate)
    return std::unexpected(Error::unsupported);
  multiplier_.store(multiplier, std::memory_order_relaxed);
  return {};
}

void Pcm::render(float* left, float* right, std::size_t frames) noexcept {
  const auto limit = published_.load(std::memory_order_acquire);
  const auto step = source_rate_ * static_cast<std::uint64_t>(multiplier_.load(std::memory_order_relaxed) * scale);
  const auto amplitude = volume_.load(std::memory_order_relaxed) / 32768.0F;
  std::size_t i = 0;
  for (; i < frames && reading_ < limit; ++i) {
    const auto& slot = slots_[reading_ % output_slots];
    const auto* a = slot.samples.data() + (cursor_ - slot.begin) * channels_;
    const auto* b = a;
    if (cursor_ + 1 < slot.end) b += channels_;
    else if (reading_ + 1 < limit) b = slots_[(reading_ + 1) % output_slots].samples.data();
    const auto fraction = static_cast<float>(phase_) / static_cast<float>(denominator_);
    const auto sample = [&](unsigned c) { return (a[c] + (b[c] - a[c]) * fraction) * amplitude; };
    const auto l = sample(0), r = channels_ == 1 ? l : sample(1);
    left[i] = right ? l : (l + r) * 0.5F;
    if (right) right[i] = r;

    phase_ += step;
    auto advance = phase_ / denominator_;
    phase_ %= denominator_;
    // One device frame can span several short packets. Never charge
    // silence or skip samples that arrive after this callback's snapshot.
    while (advance && reading_ < limit) {
      const auto end = slots_[reading_ % output_slots].end;
      const auto count = std::min(advance, end - cursor_);
      cursor_ += count;
      advance -= count;
      if (cursor_ == end) ++reading_;
    }
    // A callback can consume the last available whole frame exactly.
    // Keep its fractional position if the next packet arrives in time.
    if (advance) phase_ = 0;
  }
  if (i < frames) {
    phase_ = 0;
    std::fill_n(left + i, frames - i, 0.0F);
    if (right) std::fill_n(right + i, frames - i, 0.0F);
  }
  played_.store(cursor_, std::memory_order_release);
}

} // namespace cgpui::media::coreaudio

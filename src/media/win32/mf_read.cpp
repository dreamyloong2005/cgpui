#include "mf_internal.hpp"

#include <limits>

namespace cgpui::media::mf {
namespace {

// Trim the first overlapping block to the next complete interleaved
// sample frame. Guard a large timestamp gap before scaling by the rate.
bool after_seek(AudioBlock& block, Time target, const Format& format) {
  if (block.pts >= target) return true;
  const auto gap = (target - block.pts).count();
  const auto frames = block.pcm.size() / format.channels;
  if (gap > static_cast<Time::rep>(frames) * 1'000'000 / format.sample_rate) return false;
  const auto skip = (gap * format.sample_rate + 999'999) / 1'000'000;
  if (skip >= static_cast<Time::rep>(frames)) return false;
  block.pcm.erase(block.pcm.begin(), block.pcm.begin() + skip * format.channels);
  block.pts += Time(skip * 1'000'000 / format.sample_rate);
  return true;
}

bool after_seek(VideoFrame& frame, Time target) {
  if (frame.pts >= target) return true;
  const auto gap = target - frame.pts;
  if (frame.duration <= gap) return false;
  frame.duration -= gap;
  frame.pts = target;
  return true;
}

} // namespace

Result<void> Reader::seek(Time target, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (target < Time{} || target > format_.duration ||
      target.count() > std::numeric_limits<LONGLONG>::max() / 10)
    return std::unexpected(Error::seek);
  if (target != format_.duration) {
    PROPVARIANT position{};
    position.vt = VT_I8;
    // Some system AVI readers trim the first 2 ms of PCM after seeking.
    // Decode a short preroll before the requested instant, then trim on
    // the sample timeline. At file start preserve the native PTS gap.
    constexpr auto preroll = std::chrono::milliseconds(40);
    position.hVal.QuadPart = (target > preroll ? target - preroll : Time{}).count() * 10;
    if (FAILED(source_->SetCurrentPosition(GUID{}, position))) return std::unexpected(Error::seek);
  }
  target_ = target;
  audio_done_ = audio_ == absent || target == format_.duration;
  video_done_ = video_ == absent || target == format_.duration;
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  return {};
}

Result<Sample> Reader::next(std::stop_token stop) try {
  // Stream ticks, type changes, empty samples, and key-frame preroll do
  // not consume a presentation slot. Bound a pathological no-progress loop.
  for (int attempt = 0; attempt < 4096; ++attempt) {
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (audio_done_ && video_done_) return Sample{End{}};
    // After one stream reaches EOS, explicitly drain just the other one:
    // ANY_STREAM can report the same exhausted stream more than once.
    const DWORD requested = audio_done_ ? video_ : video_done_ ? audio_ : MF_SOURCE_READER_ANY_STREAM;
    DWORD index{}, flags{};
    LONGLONG ticks{};
    ComPtr<IMFSample> sample;
    const auto hr = source_->ReadSample(requested, 0, &index, &flags, &ticks, &sample);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR)) return std::unexpected(Error::decode);
    if (index == absent || (index != audio_ && index != video_)) return std::unexpected(Error::unsupported);
    if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
      if (auto ok = describe(index, true); !ok) return std::unexpected(ok.error());
    }
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
      (index == audio_ ? audio_done_ : video_done_) = true;
    if (!sample) continue;
    const auto pts = Time(ticks / 10);
    auto value = index == audio_ ? audio_block(*sample.Get(), pts) : video_frame(*sample.Get(), pts, stop);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (!value) return value;
    if (auto* audio = std::get_if<AudioBlock>(&*value)) {
      if (!after_seek(*audio, target_, format_)) continue;
    } else if (!after_seek(std::get<VideoFrame>(*value), target_)) continue;
    return value;
  }
  return std::unexpected(Error::decode);
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::mf

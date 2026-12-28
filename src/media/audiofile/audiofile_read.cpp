#include "audiofile_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::media::audiofile {

Format Reader::format() const { return format_; }
bool Reader::audio_finished() const { return cursor_ == frames_; }
bool Reader::video_finished() const { return true; }

std::optional<Time> Reader::next_audio_pts() const {
  if (audio_finished()) return {};
  return Time(cursor_ * 1'000'000 / format_.sample_rate);
}

bool Reader::at(SInt64 frame) const {
  SInt64 actual = -1;
  return ExtAudioFileTell(file_, &actual) == noErr && actual == frame;
}

Result<void> Reader::position(SInt64 frame, std::stop_token stop) {
  // End is logical. The next seek back always repositions the file.
  if (frame != frames_) {
    aligned_ = false;
    const bool ok = ExtAudioFileSeek(file_, frame) == noErr && at(frame);
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (!ok) return std::unexpected(Error::seek);
  }
  cursor_ = frame;
  aligned_ = true;
  return {};
}

Result<void> Reader::seek(Time target, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (target < Time{} || target > format_.duration) return std::unexpected(Error::seek);
  // First complete sample at or after target. Both products fit in signed
  // 64 bits at seven days and 192 kHz.
  return position((target.count() * format_.sample_rate + 999'999) / 1'000'000, stop);
}

Result<Sample> Reader::next(std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  const auto pts = next_audio_pts();
  if (!pts) return Sample{End{}};
  if (!aligned_) {
    if (auto ok = position(cursor_, stop); !ok) return std::unexpected(ok.error());
  }
  const auto count = static_cast<UInt32>(std::min<SInt64>(frames_ - cursor_, format_.sample_rate / 25));
  const auto samples = count * format_.channels;
  const auto bytes = samples * 2u;
  AudioBlock block{*pts, std::vector<std::int16_t>(samples)};
  AudioBufferList buffers{};
  buffers.mNumberBuffers = 1;
  buffers.mBuffers[0] = {format_.channels, bytes, block.pcm.data()};
  // A failed, cancelled or short read can still move the native decoder.
  // Commit only a fully verified block; retries seek to the last published cursor.
  aligned_ = false;
  UInt32 got = count;
  const auto status = ExtAudioFileRead(file_, &got, &buffers);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (status != noErr) return std::unexpected(Error::decode);
  const auto& buffer = buffers.mBuffers[0];
  if (got != count || buffers.mNumberBuffers != 1 || buffer.mNumberChannels != format_.channels ||
      buffer.mDataByteSize != bytes || buffer.mData != block.pcm.data() || !at(cursor_ + count))
    return std::unexpected(Error::corrupt);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  cursor_ += count;
  aligned_ = true;
  return Sample{std::move(block)};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::audiofile

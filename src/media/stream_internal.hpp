#pragma once

#include "session_internal.hpp"

#include <deque>

namespace cgpui::media::detail {

using Clock = std::chrono::steady_clock;
constexpr std::size_t video_bytes = 64 * 1024 * 1024;
constexpr std::size_t video_slots = 6;
constexpr std::size_t waveform_bins = 256;

struct Stream {
  std::unique_ptr<Decoder> decoder;
  std::unique_ptr<AudioOutput> audio;
  Playback view;
  Time base{};
  bool eof = false, running = false;
  bool output_lost = false;
  std::uint64_t output_epoch = 0;
  float gain = -1, applied_rate = 0;

  std::deque<std::shared_ptr<VideoFrame>> pending;
  std::size_t bytes = 0;
  std::optional<Time> last_video;
  std::optional<AudioBlock> block;
  std::deque<AudioBlock> lookahead;
  std::size_t ahead_bytes = 0;
  std::size_t offset = 0;
  std::uint64_t padding = 0;
  OutputStatus buffers;
  Clock::time_point last_tick{};
  std::chrono::duration<double, Time::period> fraction{};
  bool drained = false;

  Result<void> open(const Request& r, const OpenDecoder& decode);
  Result<void> reposition(const Request& r);
  Result<void> connect_output(const Request& r);
  Result<void> output_failure(Error error);
  void discard_buffers();
  Result<void> tick(const Request& r);
  bool audio_finished() const;
  Result<void> fill(std::stop_token stop);
  Result<void> stage(AudioBlock samples);
  Result<bool> fill_audio_gap();
  Result<void> send();
  Result<void> enqueue(VideoFrame frame);
  void present();
  Result<void> advance(bool play);
  Result<void> set_rate(float multiplier);
  Result<void> set_running(bool enabled);
};

} // namespace cgpui::media::detail

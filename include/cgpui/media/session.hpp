#pragma once

#include "cgpui/media/output.hpp"
#include "cgpui/media/waveform.hpp"

#include <filesystem>
#include <functional>
#include <optional>

namespace cgpui::media {

using OpenDecoder = std::function<Result<std::unique_ptr<Decoder>>(
    const std::filesystem::path&, std::stop_token)>;
using OpenOutput = std::function<Result<std::unique_ptr<AudioOutput>>(Format)>;

enum class Phase { closed, opening, buffering, playing, paused, ended, failed, suspending, suspended };

struct PlaybackMetrics {
  std::size_t decoded_video = 0, dropped_video = 0, underruns = 0;
  std::size_t peak_video_bytes = 0, peak_buffers = 0;
  std::uint64_t silence_frames = 0, trimmed_frames = 0, stale = 0;
  std::uint64_t submitted = 0, played = 0; // current seek only
  std::optional<std::uint64_t> output_starvations; // current output/seek; not client queue underruns
};

struct Playback {
  Phase phase = Phase::closed;
  Format format{};
  Time position{};
  std::uint64_t generation = 0;
  bool muted = false, wants_play = false;
  float volume = 1;
  std::optional<Error> error;
  std::shared_ptr<const VideoFrame> frame;
  std::vector<Peak> waveform; // mixed channels, bins populated as decoded
  PlaybackMetrics metrics{};
  float rate = 1; // Requested speed, not an acknowledgement from the output.
  bool rate_supported = false;
  bool rate_pending = false; // Poll even when paused until the worker settles a change.
  std::uint64_t source = 0; // Changes on open, retained across seek, zero when closed.
  bool output_lost = false; // Failed output only, not an unavailable decoder.
  bool gain_pending = false; // Volume/mute intent can precede the endpoint reply.
  bool play_pending = false; // Also true when a pending Start was just reversed.

  // Poll only while the worker may still publish a change on its own.
  [[nodiscard]] bool needs_poll() const;
};

// One owner controls the session. All backend work, including destruction,
// runs on a dedicated worker. Commands are asynchronous; status() is a
// consistent snapshot. A new open or seek retires published frames at once.
class MediaSession {
 public:
  MediaSession(OpenDecoder decoder, OpenOutput audio);
  ~MediaSession();
  MediaSession(const MediaSession&) = delete;
  MediaSession& operator=(const MediaSession&) = delete;

  void open(std::filesystem::path file, bool autoplay = false);
  // New source, initially paused. Reject empty paths and negative offsets;
  // duration and seek errors are asynchronous. The host must authorize anew.
  [[nodiscard]] bool open_at(std::filesystem::path file, Time target);
  void close();
  bool play();
  bool pause();
  // Suspend retires output and queued data asynchronously; resume restores play intent.
  bool suspend();
  bool resume();
  bool seek(Time target);
  // Rebuffer the same source and position. Preserve play intent except
  // on output failure (retry paused). Acceptance is not a successful open.
  bool reopen_output();
  // Like reopen_output(), but replace the factory for this and subsequent
  // opens, including retries. Never falls back to the old factory on failure.
  bool select_output(OpenOutput output);
  void set_volume(float volume);
  void set_muted(bool muted);
  // Changed request in [0.5, 2]. Survives reopen; output errors are asynchronous.
  bool set_rate(float multiplier);
  [[nodiscard]] Playback status() const;
  // Compare without copying waveform data. Only position changes are
  // coalesced; a new picture or control state is always significant.
  [[nodiscard]] bool presentation_changed(const Playback& shown, Time interval = {}) const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::media

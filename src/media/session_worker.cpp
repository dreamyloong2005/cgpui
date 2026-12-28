#include "stream_internal.hpp"

#include <utility>

namespace cgpui::media {
using namespace std::chrono_literals;

void MediaSession::State::run() {
  std::unique_ptr<detail::Stream> stream;
  std::uint64_t revision = 0, failure = 0;
  bool poll = false;
  for (;;) {
    detail::Request job;
    bool opening;
    {
      std::unique_lock lock(mutex);
      const auto dirty = [&] { return quit || request.version != revision; };
      if (poll) changed.wait_for(lock, 5ms, dirty);
      else changed.wait(lock, dirty);
      if (quit) return;
      job = request;
      opening = visible.phase == Phase::opening;
      revision = job.version;
    }
    poll = false;
    if (!job.active) {
      stream.reset();
      continue;
    }
    if (job.suspended) {
      park(job, stream);
      continue;
    }
    if (job.generation == failure) continue;
    Result<void> result;
    try {
      const bool preparing = !stream || stream->view.generation != job.generation;
      // A quick suspend/resume can skip park() while the first output
      // factory is blocked. A matching source alone is not an accepted
      // decoder: start the open again instead of implicitly seeking to 0.
      if (opening) {
        stream.reset();
        stream = std::make_unique<detail::Stream>();
        result = stream->open(job, decode);
      } else if (!stream || stream->view.source != job.source) {
        // A failure can retire an accepted decoder while a new seek,
        // output change or resume is queued. A path is not its identity.
        stream.reset();
        result = std::unexpected(Error::unavailable);
      } else if (stream->view.generation != job.generation) {
        result = stream->reposition(job);
      }
      if (result && preparing) {
        std::lock_guard lock(mutex);
        if (request.generation == job.generation) {
          visible.format = stream->view.format;
          visible.position = job.target;
          visible.rate_supported = stream->view.rate_supported;
          visible.phase = Phase::buffering;
          // A blocked open or seek may have outlived a rate request the
          // device cannot support. Only apply the current controls.
          if (request.version != revision) continue;
        }
      }
      if (result) result = stream->tick(job);
      // Settle elapsed media time at the old rate. status(), decoding and
      // rate() can block: an obsolete refusal is not a device failure.
      if (result && stream->view.phase != Phase::ended && stream->applied_rate != job.rate) {
        {
          std::lock_guard lock(mutex);
          if (quit) return;
          if (request.version != revision) continue;
        }
        result = stream->set_rate(job.rate);
        if (!result && result.error() == Error::unsupported) {
          std::lock_guard lock(mutex);
          if (request.generation == job.generation && request.rate != job.rate) continue;
        }
      }
      // Opening, seeking and prebuffering can block. Do not start the
      // device using a superseded play or gain decision after they finish.
      if (result && stream->view.phase == Phase::playing && !stream->running) {
        {
          std::lock_guard lock(mutex);
          if (quit) return;
          if (request.version != revision) continue;
        }
        result = stream->set_running(true);
      }
    } catch (const std::bad_alloc&) {
      result = std::unexpected(Error::limit);
    } catch (...) {
      result = std::unexpected(Error::decode);
    }

    // The old voice and its buffers are quiescent before publishing a
    // backend failure. Only a fresh open may obtain another decoder.
    const bool lost = !result && stream && stream->output_lost && result.error() == Error::unavailable;
    if (lost) {
      // Keep the open decoder and validated format for an explicit retry.
      // Reopening the same file name could silently change the source.
      stream->audio.reset();
      stream->discard_buffers();
    } else if (!result && (!stream || !stream->decoder || !job.cancel.stop_requested()))
      stream.reset();

    std::lock_guard lock(mutex);
    if (request.generation != job.generation) {
      ++stale;
      continue;
    }
    if (!result) {
      failure = job.generation;
      visible.output_lost = lost;
      if (lost) {
        visible.format = stream->view.format;
        if (opening) visible.position = job.target;
      }
      visible.phase = Phase::failed;
      visible.rate_pending = false;
      visible.gain_pending = false;
      visible.play_pending = false;
      visible.error = result.error();
      visible.frame.reset();
      visible.wants_play = request.play = false;
      continue;
    }
    if (request.version != revision) continue;
    visible = stream->view;
    visible.metrics.stale = stale;
    visible.volume = job.volume;
    visible.rate = job.rate;
    visible.muted = job.muted;
    if (visible.phase == Phase::ended) request.play = false;
    visible.wants_play = request.play;
    poll = visible.phase == Phase::playing || visible.phase == Phase::buffering;
  }
}

} // namespace cgpui::media

#include "stream_internal.hpp"

#include <utility>

namespace cgpui::media {

bool MediaSession::reopen_output() {
  return state_->switch_output({});
}

bool MediaSession::select_output(OpenOutput output) {
  if (!output) return false;
  return state_->switch_output(std::make_shared<const OpenOutput>(std::move(output)));
}

bool MediaSession::State::switch_output(std::shared_ptr<const OpenOutput> next) {
  std::unique_lock lock(mutex);
  auto& p = visible;
  if (!request.active || !p.format.channels || !request.output ||
      (p.phase != Phase::paused && p.phase != Phase::playing &&
       !(p.phase == Phase::failed && p.output_lost))) return false;
  // A job keeps its own reference. Never copy or destroy caller-supplied
  // captures under the snapshot mutex, even for a failed selection.
  if (next) request.output.swap(next);
  ++request.output_epoch;
  p.error.reset();
  p.output_lost = false;
  p.phase = Phase::buffering;
  replace(lock, p.position);
  return true;
}

namespace detail {

Result<void> Stream::output_failure(Error error) {
  output_lost = error == Error::unavailable;
  return std::unexpected(error);
}

Result<void> Stream::connect_output(const Request& r) {
  // Never hold two endpoint owners at once. The device starts paused and
  // tick() restores gain before any PCM, and speed before starting it.
  audio.reset();
  output_lost = false;
  gain = -1;
  if (!r.output) return std::unexpected(Error::unavailable);
  if (r.cancel.stop_requested()) return std::unexpected(Error::cancelled);
  auto device = (*r.output)(view.format);
  if (!device) return output_failure(device.error());
  if (!*device) return output_failure(Error::unavailable);
  audio = std::move(*device);
  output_epoch = r.output_epoch;
  view.rate_supported = audio->supports_rate();
  return {};
}

void Stream::discard_buffers() {
  running = drained = eof = false;
  applied_rate = 0;
  fraction = {};
  pending.clear();
  block.reset();
  lookahead.clear();
  ahead_bytes = 0;
  last_video.reset();
  bytes = offset = padding = 0;
  buffers = {};
  view.frame.reset();
  view.metrics.played = view.metrics.submitted = 0;
  view.metrics.output_starvations.reset();
}

} // namespace detail
} // namespace cgpui::media

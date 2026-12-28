#include "session_internal.hpp"

#include <utility>

namespace cgpui::media {

void MediaSession::open(std::filesystem::path file, bool autoplay) {
  state_->start(std::move(file), {}, autoplay);
}

bool MediaSession::open_at(std::filesystem::path file, Time target) {
  if (file.empty() || target < Time{}) return false;
  state_->start(std::move(file), target, false);
  return true;
}

void MediaSession::State::start(std::filesystem::path file, Time target, bool autoplay) {
  std::unique_lock lock(mutex);
  ++request.source;
  request.path = std::move(file);
  request.suspended = request.retain_decoder = false;
  request.active = true;
  request.play = autoplay;
  stale = 0;
  visible = {.phase = Phase::opening, .source = request.source};
  replace(lock, target);
}

} // namespace cgpui::media

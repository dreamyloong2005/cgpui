#include "progress_internal.hpp"

namespace cgpui::media::coreaudio {

void Progress::observe(OutputStatus status, TimePoint now) {
  if (!status.queued) waiting_.reset();
  else if (!waiting_ || status.played != played_) waiting_ = now;
  played_ = status.played;
}

bool Progress::stalled(TimePoint now) const {
  return waiting_ && now - *waiting_ >= std::chrono::seconds(3);
}

} // namespace cgpui::media::coreaudio

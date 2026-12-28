#pragma once

#include "cgpui/media/output.hpp"

namespace cgpui::media::coreaudio {

// Worker-only. A silent device is not stalled unless it owes us PCM.
class Progress {
 public:
  using TimePoint = std::chrono::steady_clock::time_point;
  void observe(OutputStatus status, TimePoint now);
  [[nodiscard]] bool stalled(TimePoint now) const;

 private:
  std::optional<TimePoint> waiting_;
  std::uint64_t played_ = 0;
};

} // namespace cgpui::media::coreaudio

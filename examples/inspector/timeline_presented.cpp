#include "timeline_presented.hpp"

#include <initializer_list>

namespace inspector {

void Presented::set_stages(const cgpui::RendererFrameTimings& timings) {
  // Reject partial or overflowed totals without ever summing unchecked durations.
  stages = {};
  if (timings.saturated || !timings.total_nanoseconds) return;
  auto left = timings.total_nanoseconds;
  for (auto ns : {timings.pacing_wait_nanoseconds, timings.resource_preparation_nanoseconds,
                  timings.image_acquisition_nanoseconds, timings.command_recording_nanoseconds,
                  timings.queue_submission_nanoseconds, timings.presentation_nanoseconds}) {
    if (ns > left) return;
    left -= ns;
  }
  if (!left) stages = timings;
}

} // namespace inspector

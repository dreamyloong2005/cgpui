#include "timeline.hpp"

#include <algorithm>

namespace inspector {
using namespace cgpui;
static_assert(Timeline::step_limit < Timeline::capacity);

bool Timeline::record(WindowRuntimeId window, const EventDispatchRecord& event,
                      const ViewInputState* input, const DispatchTrace* trace) {
  if (!accepts(window)) return false;
  const auto& route = event.route;
  Dispatch summary{event.event_kind, event.view_id.value, route.target_element_id,
                   route.element_ancestry.size(), event.result.consumed, event.result.cancelled, {}};
  if (trace) {
    // Append in return order, then the summary, then any change in input owners.
    // Thus a detail row can never outlive the summary it references.
    const auto count = std::min(step_limit, trace->steps.size());
    const auto sequence = sequence_ + count + 1;
    summary.steps = count;
    // Preflight and omitted calls may have requested a stronger invalidation.
    summary.invalidation = trace->invalidation;
    summary.truncated = trace->truncated || trace->steps.size() > count;
    for (std::size_t i = 0; i < count; ++i)
      push({0, window, HandlerReturn{sequence, i + 1, trace->steps[i]}});
  }
  push({0, window, summary});
  observe_input(window, input);
  return true;
}

} // namespace inspector

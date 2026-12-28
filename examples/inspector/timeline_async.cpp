#include "timeline.hpp"

namespace inspector {

bool Timeline::record(const cgpui::AsyncInvalidation& request) {
  if (!accepts(request.window) || !request.invocation ||
      request.invalidation == cgpui::DispatchInvalidation::none) return false;
  // Requests can coalesce into a single draw. Keep each origin, even if a
  // stronger request from the same callback immediately follows.
  return push({0, request.window, request});
}

} // namespace inspector

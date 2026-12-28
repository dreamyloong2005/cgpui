#pragma once

#include "../../examples/inspector/session.hpp"

namespace shader_probe {

// Both explicit capture requests run in one probe timer tick. Locate that
// exact tick rather than accepting a reload or readiness wake as evidence.
inline bool paired_requests(const inspector::Session& session, cgpui::TimerId timer,
                            std::uint64_t revision, std::uint64_t& last) {
  std::uint64_t invocation = 0;
  for (const auto& row : session.timeline.entries()) {
    const auto* request = std::get_if<cgpui::AsyncInvalidation>(&row.detail);
    if (!request || request->origin != cgpui::AsyncOrigin::timer ||
        request->source_id != timer.value || request->revision != revision ||
        request->invalidation != cgpui::DispatchInvalidation::render ||
        request->invocation <= last) continue;
    if (row.window == session.other) invocation = request->invocation;
    if (row.window == session.root && invocation == request->invocation) {
      last = invocation;
      return true;
    }
  }
  return false;
}

} // namespace shader_probe

#pragma once

#include "../../examples/inspector/session.hpp"
#include "shader_capture.hpp"
#include "shader_rejection.hpp"

#include <iostream>

namespace shader_probe {

inline bool same_stages(const inspector::Presented& row, const FrameSample& frame) {
  const auto& renderer = frame.statistics.renderer_frame;
  if (!renderer || row.revision != frame.resource_revision) return false;
  if (!row.ui_timings || row.ui_timings != frame.ui_timings) return false;
  const auto& a = row.stages;
  const auto& b = renderer->timings;
  return !a.saturated && !b.saturated && a.total_nanoseconds && a.total_nanoseconds == b.total_nanoseconds &&
         a.pacing_wait_nanoseconds == b.pacing_wait_nanoseconds &&
         a.resource_preparation_nanoseconds == b.resource_preparation_nanoseconds &&
         a.image_acquisition_nanoseconds == b.image_acquisition_nanoseconds &&
         a.command_recording_nanoseconds == b.command_recording_nanoseconds &&
         a.queue_submission_nanoseconds == b.queue_submission_nanoseconds &&
         a.presentation_nanoseconds == b.presentation_nanoseconds;
}

// Check inspector metadata only when tracing, never in latency measurements.
inline bool trace_matches(const inspector::Session& session, Step step, const FrameSample& a,
                          const FrameSample& b, bool reject_target) {
  using namespace inspector;
  const auto& log = session.timeline;
  if (!log.active() || log.paused()) return false;
  bool first = false, second = false, action = false, update = false;
  std::uint64_t key_row = 0;
  for (const auto& row : log.entries()) {
    if (row.window == session.tool) return false;
    if (const auto* present = std::get_if<Presented>(&row.detail)) {
      if (present->revision != a.resource_revision) continue;
      if (row.window == session.root && present->frame == a.key.present_sequence) first = same_stages(*present, a);
      if (row.window == session.other && present->frame == b.key.present_sequence) second = same_stages(*present, b);
    } else if (const auto* dispatch = std::get_if<Dispatch>(&row.detail)) {
      if (row.window == session.root && dispatch->kind == EventKind::keyboard_key && dispatch->consumed &&
          dispatch->invalidation == DispatchInvalidation::render && !dispatch->truncated &&
          dispatch->steps.value_or(0) >= 2)
        key_row = row.sequence;
    } else if (const auto* handler = std::get_if<HandlerReturn>(&row.detail)) {
      if (row.window == session.root && handler->dispatch_sequence == key_row &&
          handler->step.stage == DispatchStage::view && handler->step.result.consumed &&
          handler->step.invalidation == DispatchInvalidation::render && handler->step.elapsed_ns)
        action = true;
    } else if (const auto* reload = std::get_if<Reload>(&row.detail)) {
      if (row.window.value || reload->active != a.resource_revision) continue;
      if (step == broken && reload->result == Commit::rejected) {
        if (update || !rejected_reload(reject_target, *reload)) return false;
        update = true;
      } else if (step != broken && reload->attempted == a.resource_revision && reload->result == Commit::applied)
        update = true;
    }
  }
  if (first && second && (step == key ? action : update)) return true;
  std::cerr << "Timeline rows=" << log.entries().size() << " r" << a.resource_revision
            << " frames=" << a.key.present_sequence << "/" << b.key.present_sequence
            << " found=" << first << "/" << second << " key=" << action << " reload=" << update << '\n';
  return false;
}
} // namespace shader_probe

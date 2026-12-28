#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("examples/inspector/mcpp.toml", 40, {"panel_attempt.cpp"});
  check("examples/inspector/timeline.hpp", 85, {"observation/attempt.hpp", "cgpui::MissedAttempt"},
        {"FrameObserver", "CaptureTicket", "FramePixels"});
  check("examples/inspector/timeline.cpp", 110,
        {"const MissedAttempt&", "accepts(attempt.window)", "AttemptStop::not_ready", "run->last"},
        {"take_missed_attempt", "request_capture", "attempt_lines("});
  check("examples/inspector/panel_attempt.hpp", 20, {"attempt_lines("}, {"switch (", "session.hpp"});
  check("examples/inspector/panel_attempt.cpp", 45,
        {"attempt_lines(", "AttemptStop::sample_limit", "AttemptStop::not_ready", "attempt.dropped"},
        {"FrameSample", "FrameObserver", "PaintList", "present_sequence", "request_", "set_after_"});
  check("examples/inspector/panel_timeline.cpp", 155, {"attempt_lines("}, {"take_missed_attempt("});
  const auto control = check("examples/inspector/session_trace.cpp", 40,
      {"Session::drain_attempts()", "take_missed_attempt()", "set_attempt_limit(", "timeline.paused()"},
      {"set_after_", "request_", "schedule_", "FrameSample", "latest("});
  const auto session = check("examples/inspector/session.cpp", 100,
      {"set_after_frame_callback(", "set_after_event_callback(", "timeline.record(*current)"},
      {"set_after_render_callback(", "schedule_repeating_timer("});
  const auto live = check("examples/inspector/live_session.cpp", 100, {"timeline.record(Reload"});
  if (control.find("drain_attempts();") >= control.find("timeline.pause();") ||
      session.find("drain_attempts();") >= session.find("timeline.record(cx.window_runtime_id") ||
      session.find("drain_attempts();", session.find("Session::after_frame(")) >= session.find("timeline.record(*current)") ||
      live.find("drain_attempts();") >= live.find("timeline.record(Reload"))
    throw std::runtime_error("Drain missed draws before freezing the log or recording subsequent observations");
  check("tests/devtools/mcpp.toml", 60, {"timeline_attempt_test.cpp"});
  check("tests/devtools/timeline_attempt_test.cpp", 135,
        {"is_trivially_copyable_v<Entry>", "attempt_lines(", "TestApp", "TraceControl::older",
         "take_missed_attempt(", "admission_storm()"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}

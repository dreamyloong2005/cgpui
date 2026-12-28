#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  const auto metadata_only = {"FrameSample", "FrameKey", "Renderer", "CaptureTicket", "std::string",
                              "shared_ptr", "thread_local", "std::function", "PlatformEvent"};
  check("include/cgpui/ui/observation/attempt.hpp", 30,
        {"struct MissedAttempt", "enum class AttemptStop", "max_entries = 128", "dropped"}, metadata_only);
  check("include/cgpui/ui/observation/observer.hpp", 90,
        {"set_attempt_limit(", "take_missed_attempt("}, {"AttemptHistory", "std::deque", "thread_local"});
  check("src/ui/observation/attempt_history_internal.hpp", 35,
        {"using AttemptHistory = BoundedHistory<MissedAttempt>", "std::vector<Record>"}, metadata_only);
  check("src/ui/observation/attempt_history.cpp", 55,
        {"Record::max_entries", "BoundedHistory<MissedAttempt>", "BoundedHistory<Record>::push(",
         "BoundedHistory<Record>::take(", "epoch != epoch_", "record.order = ++order"},
        {"push_back(", "emplace_back(", "thread_local", "shared_ptr", "set_after_", "FrameSample"});
  check("src/ui/observation/observer_state_internal.hpp", 95, {"detail::AttemptHistory"});
  check("src/ui/observation/observer.cpp", 275,
        {"state_.attempts.push(", "AttemptStop::sample_limit", "AttemptStop::not_ready", "slot->attempt == attempt_"},
        {"std::vector<MissedAttempt>", "set_after_", "request_pixel_capture(", "last_frame_pixels("});
  for (auto name : {"runtime_renderer_frame_results.cpp", "runtime_window_frame_results.cpp", "render_view.cpp"})
    check("src/ui/" + std::string(name), 160, {"sample"}, {"MissedAttempt", "AttemptHistory", "AttemptStop"});
  check("tests/ui/mcpp.toml", 220, {"missed_attempt_runtime_test.cpp", "missed_attempt_scope_test.cpp"});
  check("tests/ui/missed_attempt_runtime_test.cpp", 130,
        {"is_trivially_copyable_v", "AttemptStop::before_stage", "AttemptStop::after_present", "ticket.pixels()"});
  check("tests/ui/missed_attempt_scope_test.cpp", 115,
        {"set_attempt_limit(0)", "exclude_window(", "on_present", "take_missed_attempt()"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}

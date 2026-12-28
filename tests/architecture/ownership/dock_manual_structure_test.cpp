#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  const auto package = check("tests/dock/mcpp.toml", 80,
                             {"manual_snapshot.cpp", "manual_log.cpp", "[targets.lab_dock_manual]",
                              "main = \"manual_main.cpp\"", "manual_test.cpp", "[test]"});
  if (package.substr(package.find("[test]")).contains("manual_main.cpp"))
    throw std::runtime_error("manual observation must remain opt-in");
  // No platform-specific adapters here. Observe the same workspace as
  // lab_dock, without synthesizing input, taking pixels, or forcing focus.
  const inspector_guard::Keys forbidden{
      "system_input.hpp", "system_probe.hpp", "TestApp", "TestContext", "handle_event(",
      "set_after_event_callback(", "dispatch_", ".detach(", ".return_window(", "request_capture(",
      "windows.h", "AppKit/", "xcb/", "SendInput(", "PostMessage", "CGEventPost", "SetFocus("};
  check("tests/dock/manual_main.cpp", 145,
        {"--check", "--observe", "workspace.attach(", "FrameObserver", "system_of(",
         "same_device(", "schedule_repeating_timer(", "manual_snapshot(", "log->finish(",
         "set_close_requested_callback("}, forbidden);
  check("tests/dock/manual_snapshot.hpp", 30, {"manual_snapshot("}, {"#include \"cgpui/", "workspace.hpp"});
  check("tests/dock/manual_snapshot.cpp", 140,
        {"workspace.desktop().ordered_displays(", "observer.latest(", "layout.valid()", "diagnostics_snapshot(",
         "workspace.desktop().display_state(", "workspace.pending_placement(", "workspace.native_drop_available()",
         "pointer_captured", "pointer_capture_state()", "can_undo()", "frame->bounds"}, forbidden);
  check("tests/dock/manual_log.hpp", 45, {"class ManualLog"}, {"workspace.hpp", "#include \"cgpui/"});
  check("tests/dock/manual_log.cpp", 70,
        {"dock.manual ", "unverified", "ManualLog::sample(", "ManualLog::finish(",
         "\"schema\":3", "\"run_id\"", "std::random_device"}, forbidden);
  check("tests/ci/dock_manual_report_fixture_test.py", 190,
        {"dock.main(", "unverified", "pending", "test_reject_spliced_runs", "assertNotIn('run_id'"});
  check("scripts/dev/dock_manual_report.py", 165,
        {"def summarize(", "preflight_only", "observation_only", "physical", "unverified",
         "manual_review='pending'", "display_decreases_from_capture", "same_runtime_scale_changes",
         "row['schema'] in (2, 3)", "run_id == row['run_id']", "observation(snapshot,", "placement.observe(",
         "--transitions", "transitions=False", "require(row['schema'] == 3)", "changes.observe(snapshot, mismatch)",
         "--round-trips", "round_trips=False", "trips.observe(snapshot, mismatch)"},
        {"subprocess", "ctypes", "shell=True", "class RoundTripCounts", "def observation("});
  check("scripts/dev/dock_manual_snapshot.py", 105,
        {"def observation(", "validate_window(", "def active_windows(", "w['id'], w['runtime']",
         "def capture_context(", "dragging_with_capture", "runtime not in runtimes"},
        {"subprocess", "ctypes", "print(", "open(", "run_id", "physical=", "RoundTripCounts"});
  check("scripts/dev/dock_manual_placement.py", 75,
        {"def validate_window(", "class PlacementCounts", "w['id'], w['runtime']", "self.previous = current",
         "normal_return_with_clear", "pending_final", "unknown_state_samples"},
        {"subprocess", "ctypes", "print(", "open(", "run_id", "bounds"});
  check("tests/ci/dock_manual_placement_fixture_test.py", 145,
        {"test_legacy_unchanged_but_never_mixed", "test_cli_redacts_identifiers_and_coordinates",
         "test_missing_inactive_or_replaced_windows_break_continuity", "normal_return_with_clear"});
  check("scripts/dev/dock_manual_transitions.py", 85,
        {"class TransitionCounts", "active_windows(snapshot)", "not window['presented']", "interrupted_gaps",
         "after_gap", "resumed_unchanged", "capture_context(active, mismatch)", "0 < displays < self._display_count",
         "self._recovery.observe(", "post_decrease=self._recovery.summary()"},
        {"subprocess", "ctypes", "print(", "open(", "run_id", "bounds", "document_bytes", "physical="});
  check("tests/ci/dock_manual_transitions_fixture_test.py", 170,
        {"test_overlapping_gaps_follow_owners_not_list_positions", "test_opt_in_cli_is_additive_and_redacted",
         "test_decreases_classified_once_from_all_previous_active_windows",
         "test_reject_legacy_and_spliced_runs_without_partial_output", "preflight_only"});
  check("scripts/dev/dock_manual_recovery.py", 75,
        {"class RecoveryCounts", "active.get(self._source)", "snapshot['preview'] is not None",
         "platform_unknown_later", "display_count_changed", "input_changed", "pending_final",
         "_topology(snapshot['displays'])", "preview and self._preview_cleared"},
        {"subprocess", "ctypes", "print(", "open(", "run_id", "bounds", "document_bytes", "physical="});
  check("tests/ci/dock_manual_recovery_fixture_test.py", 125,
        {"test_delayed_clear_waits_for_every_signal_including_detach_preview",
         "test_takeover_or_reacquisition_cannot_resolve_original_decrease",
         "test_same_count_topology_change_interrupts_but_reordering_does_not", "test_reappearing_preview_is_new_input",
         "test_missing_or_untrusted_source_never_bridges_a_gap", "unverified", "pending"});
  check("scripts/dev/dock_manual_round_trips.py", 155,
        {"class RoundTripCounts", "active_windows(snapshot)", "capture_context(active, mismatch)",
         "snapshot['generation']", "self.segment.clear()", "both_directions_with_previews",
         "baseline_pending_final", "baseline_interrupted", "current.replaced(visit.owner)"},
        {"subprocess", "ctypes", "print(", "open(", "run_id", "bounds", "physical=", "json.dumps"});
  check("tests/ci/dock_manual_round_trips_fixture_test.py", 155,
        {"test_same_visit_both_directions_previews_and_delayed_baseline",
         "test_no_stitching_directions_across_windows_visits_or_unknown_frames",
         "test_missing_inactive_or_replaced_owner_and_generation_interrupt",
         "test_cli_additive_redacted_and_no_partial_output", "--round-trips", "unverified"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
